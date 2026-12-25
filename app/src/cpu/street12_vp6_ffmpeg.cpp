// street12-nx (2026-12-24, the user's Switch OLED: "idle & tutorial video clips: still slow/stuttery"): FIFA Street's
// movies (data/movies/*.vp6: EA's container, On2 VP6, 1280x720 at 29.97 fps, 5 to 8 Mbit/s) decoded by FFmpeg's VP6
// decoder instead of the game's own recompiled one.
//
// Measured on the OLED at stock clocks (build edcc87fd, out/console/oled_edcc87fd): Attract_video.vp6 (1146 pictures,
// 38.2 s) took 58.5 s, 19.6 pictures a second, while the screen was presented at a steady 60 fps and the CPU was at
// 145 % of 400 %: the decoder's jobs took ~52 ms of CPU a picture, two thirds of it in one function (sub_833A1C90, the
// macroblock decoder), and a picture's jobs are a chain, so more cores did not help. The movie is paced by its pictures:
// it played at 0.65 of its speed.
//
// The game's decoder is On2's, with a picture's macroblock rows cut into jobs of the Job Manager (sub_8339B710 makes a
// picture's: sub_8339B4B0(pbi) once per two rows, each after the one before and after the previous picture's rows it
// reads; then sub_8339B438 gives the picture to the player and returns its decoder instance, one of four). Only
// sub_8339B4B0 is replaced, through the function table (the Job Manager calls it by address): the first job of a picture
// parses the header with the game's own functions (sizes, flags, buffers), decodes the whole picture with FFmpeg,
// copies it into the game's picture buffer and counts its rows; the picture's other jobs find nothing left to do. The
// jobs' order, the player's clock, the audio and the buffers stay the game's.
//
// FFmpeg's own VP6 loop was not enough: 27 ms a picture in Ryujinx where the game's took 33, and a tutorial plays over
// the match, whose threads all go before the Job Manager's (0x3B, the lowest): 22 to 24 pictures a second. So the
// picture's rows are rendered by a second thread while the first reads the bitstream (vp6_rows.h there; the same
// pictures, 6 to 8 ms), and both go before the match's threads meanwhile (street12_vp6_priority).
//
// The instance (pbi), from the generated code:
//   +268 the header's bool decoder   +380 / +384 width / height        +388 / +392 luma / chroma pitch
//   +452 / +456 / +460 the planes' offsets in a picture buffer, whose border is 48 luma / 24 chroma samples
//   +472 macroblock rows + 6         +492 the picture being decoded    +500 the last decoded picture
//   +19286 0 for a key picture       +19300 rows done
//   +19304 / +19308 the data and its size   +19316 the previous picture's instance (0 for a key picture)
//   +19336 the decoder: +0 its instance pool, +4 its instance count
#include "street12_vp6_ffmpeg.h"

#include "street12_vp6_helper.h"

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/ppc.h>
#include <rex/system/function_dispatcher.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xmemory.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <vector>

#include <fmt/format.h>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavutil/frame.h>
#include <libavutil/pixfmt.h>
// FFmpeg's libavcodec/vp56.h (not an installed header)
typedef struct FFVp6Threads {
  int (*start)(void (*work)(void*), void* arg);
  void (*finish)(void);
  void (*wait)(int* v, int old);
  void (*wake)(int* v);
  int off;
} FFVp6Threads;
extern FFVp6Threads ff_vp6_threads;
}

REXCVAR_DEFINE_INT32(street12_vp6_ffmpeg, 1, "Street12/Media",
                     "The movies' (.vp6) decoder: 0 the game's own; 1 FFmpeg's; 2 both, the game's picture shown and "
                     "FFmpeg's compared with it ([vp6] lines)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_INT32(street12_vp6_priority, 0x32, "Street12/Media",
                     "Switch: the priority of the threads decoding a movie while it plays (0x32: before the "
                     "game's Main, 0x35, and RenderThread, 0x33, after its audio and the renderer); 0: their own")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

namespace {

using street12::vp6::Helper;
int Priority() { return REXCVAR_GET(street12_vp6_priority); }

constexpr uint32_t kRowJob = 0x8339B4B0, kInitBool = 0x8339E590, kParseHeader = 0x8339E848, kReleaseInstance = 0x8339EC00;
constexpr uint32_t kHeaderBool = 268, kWidth = 380, kHeight = 384, kPitchY = 388, kPitchUV = 392, kOffsetY = 452,
                   kOffsetU = 456, kOffsetV = 460, kRowsPlus6 = 472, kNewPicture = 492, kLastPicture = 500,
                   kInterPicture = 19286, kRowsDone = 19300, kData = 19304, kSize = 19308,
                   kPrevious = 19316, kDecoder = 19336;

PPCFunc* g_row_job = nullptr;  // the game's own
PPCFunc* g_init_bool = nullptr;
PPCFunc* g_parse_header = nullptr;
PPCFunc* g_release_instance = nullptr;

uint32_t Ld32(const uint8_t* base, uint32_t ea) {
  uint32_t v;
  std::memcpy(&v, base + ea, 4);
  return __builtin_bswap32(v);
}
void St32(uint8_t* base, uint32_t ea, uint32_t v) {
  v = __builtin_bswap32(v);
  std::memcpy(base + ea, &v, 4);
  rex::memory::MarkStoreCardsAt(base, ea, 4);
}

double MsSince(std::chrono::steady_clock::time_point t0) {
  return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

// One FFmpeg decoder.
struct Codec {
  AVCodecContext* avctx = nullptr;
  AVPacket* packet = nullptr;
  ~Codec() {
    av_packet_free(&packet);
    avcodec_free_context(&avctx);
  }
};

std::mutex g_mutex;  // the maps, the idle decoders and the counts below
std::vector<std::unique_ptr<Codec>> g_idle;

std::unique_ptr<Codec> TakeCodec() {
  {
    std::lock_guard lock(g_mutex);
    if (!g_idle.empty()) {
      auto c = std::move(g_idle.back());
      g_idle.pop_back();
      return c;
    }
  }
  auto c = std::make_unique<Codec>();
  const AVCodec* codec = avcodec_find_decoder(AV_CODEC_ID_VP6F);
  c->avctx = codec ? avcodec_alloc_context3(codec) : nullptr;
  c->packet = av_packet_alloc();
  if (!c->avctx || !c->packet) return nullptr;
  c->avctx->thread_count = 1;
  if (avcodec_open2(c->avctx, codec, nullptr) < 0) return nullptr;
  return c;
}

// A key picture and the pictures that follow it up to the next key picture. The game's jobs of a key picture do not wait
// for the picture before it, so each run of pictures has its own FFmpeg decoder; inside a run a picture's first job
// starts after the previous picture's first job is done.
struct Run {
  std::unique_ptr<Codec> codec = TakeCodec();
  ~Run() {
    if (!codec) return;
    std::lock_guard lock(g_mutex);
    if (g_idle.size() < 3) g_idle.push_back(std::move(codec));
  }
};

struct FrameDeleter {
  void operator()(AVFrame* f) const { av_frame_free(&f); }
};
using Frame = std::shared_ptr<AVFrame>;

// What each of the game's decoder instances holds: its run and its decoded picture.
struct Instance {
  std::shared_ptr<Run> run;
  Frame frame;
};
std::unordered_map<uint32_t, Instance> g_instances;

struct Counts {
  uint32_t pictures = 0, failed = 0;
  double decode_ms = 0, decode_worst = 0, copy_ms = 0;
  std::chrono::steady_clock::time_point since{}, last{};
} g_counts;

// The [vp6] line: every 10 s of a movie, and for the end of the one before when a new one starts.
void CountPicture(double decode_ms, bool failed) {
  const auto now = std::chrono::steady_clock::now();
  Counts done;
  {
    std::lock_guard lock(g_mutex);
    Counts& c = g_counts;
    const bool gap = c.pictures && now - c.last > std::chrono::seconds(1);
    if (c.pictures && (gap || now - c.since >= std::chrono::seconds(10))) {
      done = c;
      c = Counts{};
      if (!gap) c.since = done.last;
    }
    if (c.since.time_since_epoch().count() == 0) c.since = now;
    ++c.pictures;
    c.failed += failed;
    c.decode_ms += decode_ms;
    c.decode_worst = std::max(c.decode_worst, decode_ms);
    c.last = now;
  }
  if (done.pictures) {
    const double s = std::chrono::duration<double>(done.last - done.since).count();
    REXLOG_INFO("[vp6] {} pictures by FFmpeg in {:.2f} s ({:.2f} a second): decoding {:.2f} ms each (worst {:.2f}), "
                "copying {:.2f} ms; {} failed",
                done.pictures, s, s > 0 ? done.pictures / s : 0.0, done.decode_ms / done.pictures, done.decode_worst,
                done.copy_ms / done.pictures, done.failed);
  }
}

Frame Decode(Run& run, const uint8_t* data, uint32_t size) {
  if (!run.codec) return nullptr;
  Codec& c = *run.codec;
  c.packet->data = const_cast<uint8_t*>(data);  // no buffer of its own: FFmpeg takes a padded copy
  c.packet->size = int(size);
  Frame f(av_frame_alloc(), FrameDeleter{});
  const bool ok = f && avcodec_send_packet(c.avctx, c.packet) >= 0 && avcodec_receive_frame(c.avctx, f.get()) >= 0;
  c.packet->data = nullptr;
  c.packet->size = 0;
  return ok && f->format == AV_PIX_FMT_YUV420P ? f : nullptr;
}

// The picture of the instance's data, decoded; the instance's entry then holds it (the previous picture's when it could
// not be decoded: the movie goes on).
Frame DecodePicture(uint8_t* base, uint32_t pbi, bool key, uint32_t previous) {
  const auto t0 = std::chrono::steady_clock::now();
  std::shared_ptr<Run> run;
  Frame before;
  if (key) {
    run = std::make_shared<Run>();
  } else {
    std::lock_guard lock(g_mutex);
    if (auto it = g_instances.find(previous ? previous : pbi); it != g_instances.end()) {
      run = it->second.run;
      before = it->second.frame;
    }
  }
  Frame frame = run ? Decode(*run, base + Ld32(base, pbi + kData), Ld32(base, pbi + kSize)) : nullptr;
  const bool failed = !frame;
  if (failed) frame = before;
  Instance entry{std::move(run), frame};  // after the swap, the old one: released outside the lock (a run's end takes it)
  {
    std::lock_guard lock(g_mutex);
    std::swap(g_instances[pbi], entry);
  }
  CountPicture(MsSince(t0), failed);
  return frame;
}

struct Planes {
  uint32_t ea[3], pitch[3], width[3], height[3];
};
Planes PlanesOf(const uint8_t* base, uint32_t pbi) {
  Planes p;
  const uint32_t picture = Ld32(base, pbi + kNewPicture), w = Ld32(base, pbi + kWidth), h = Ld32(base, pbi + kHeight);
  const uint32_t offsets[3] = {kOffsetY, kOffsetU, kOffsetV};
  for (int k = 0; k < 3; ++k) {
    const uint32_t border = k ? 24 : 48;
    p.pitch[k] = Ld32(base, pbi + (k ? kPitchUV : kPitchY));
    p.ea[k] = picture + Ld32(base, pbi + offsets[k]) + border * (p.pitch[k] + 1);
    p.width[k] = k ? w / 2 : w;
    p.height[k] = k ? h / 2 : h;
  }
  return p;
}

void CopyRows(uint8_t* base, const Planes& p, const AVFrame& f, uint32_t first_row, uint32_t end_row) {
  for (int k = 0; k < 3; ++k) {
    const uint32_t mb = k ? 8 : 16, fw = uint32_t(k ? f.width / 2 : f.width), fh = uint32_t(k ? f.height / 2 : f.height);
    const uint32_t w = std::min(p.width[k], fw), end = std::min({end_row * mb, p.height[k], fh});
    for (uint32_t y = first_row * mb; y < end; ++y)
      std::memcpy(base + p.ea[k] + y * p.pitch[k], f.data[k] + ptrdiff_t(y) * f.linesize[k], w);
    if (first_row * mb < end)
      rex::memory::MarkStoreCardsAt(base, p.ea[k] + first_row * mb * p.pitch[k], (end - first_row * mb) * p.pitch[k]);
  }
}

void Compare(const uint8_t* base, const Planes& p, const AVFrame* f) {
  static std::atomic<uint32_t> compared{0}, differing{0};
  static std::atomic<uint64_t> most{0};
  static std::atomic<int> farthest{0};
  const uint32_t n = compared.fetch_add(1) + 1;
  uint64_t samples = 0;
  int worst = 0;
  if (f) {
    for (int k = 0; k < 3; ++k)
      for (uint32_t y = 0; y < p.height[k]; ++y) {
        const uint8_t *a = base + p.ea[k] + y * p.pitch[k], *b = f->data[k] + ptrdiff_t(y) * f->linesize[k];
        if (!std::memcmp(a, b, p.width[k])) continue;
        for (uint32_t x = 0; x < p.width[k]; ++x)
          if (a[x] != b[x]) ++samples, worst = std::max(worst, std::abs(int(a[x]) - int(b[x])));
      }
  }
  if (samples > most) most = samples;  // one movie at a time: a lost update costs a line of a diagnostic
  if (worst > farthest) farthest = worst;
  const uint32_t bad = (!f || samples) ? differing.fetch_add(1) + 1 : differing.load();
  if ((!f || samples) && bad <= 20)
    REXLOG_WARN("[vp6] picture {}: {}", n,
                f ? fmt::format("{} samples differ from the game's, by {} at most", samples, worst) : "not decoded");
  if (n % 250 == 0) REXLOG_INFO("[vp6] {} pictures compared with the game's decoder, {} different: at most {} samples of a "
                                "picture, by {} at most; the last one {}", n, bad, most.load(), farthest.load(), samples);
}

// sub_8339B4B0(pbi): the game's, two macroblock rows of a picture; here the first call does them all.
void RowJob(PPCContext& ctx, uint8_t* base) {
  static const int mode = REXCVAR_GET(street12_vp6_ffmpeg);
  const uint32_t pbi = ctx.r3.u32;
  std::atomic_thread_fence(std::memory_order_seq_cst);  // the game's lwsync
  const uint32_t first_row = Ld32(base, pbi + kRowsDone);
  Helper::Get(Priority()).Raise();

  if (mode == 2) {
    if (first_row == 0) {
      const bool key = (base[Ld32(base, pbi + kData)] & 0x80) == 0;
      DecodePicture(base, pbi, key, Ld32(base, pbi + kPrevious));
    }
    ctx.r3.u64 = pbi;
    g_row_job(ctx, base);
    if (Ld32(base, pbi + kRowsDone) * 16 == Ld32(base, pbi + kHeight)) {
      Frame f;
      {
        std::lock_guard lock(g_mutex);
        f = g_instances[pbi].frame;
      }
      Compare(base, PlanesOf(base, pbi), f.get());
    }
    return;
  }

  if (first_row != 0) return;  // the picture's first job did all its rows

  ctx.r3.u64 = pbi + kHeaderBool;
  ctx.r4.u64 = Ld32(base, pbi + kData);
  g_init_bool(ctx, base);
  ctx.r3.u64 = pbi;
  g_parse_header(ctx, base);
  const uint32_t previous = Ld32(base, pbi + kPrevious);
  const Frame frame = DecodePicture(base, pbi, base[pbi + kInterPicture] == 0, previous);
  // The game's: the previous picture's instance goes back to the pool once its probabilities have been taken.
  const uint32_t decoder = Ld32(base, pbi + kDecoder);
  if (previous && Ld32(base, decoder + 4) != 1) {
    ctx.r3.u64 = Ld32(base, decoder);
    ctx.r4.u64 = previous;
    g_release_instance(ctx, base);
  }

  const uint32_t rows = Ld32(base, pbi + kRowsPlus6) - 6;
  if (frame) {
    const auto t0 = std::chrono::steady_clock::now();
    CopyRows(base, PlanesOf(base, pbi), *frame, 0, rows);
    const double ms = MsSince(t0);
    std::lock_guard lock(g_mutex);
    g_counts.copy_ms += ms;
  }
  St32(base, pbi + kLastPicture, Ld32(base, pbi + kNewPicture));
  St32(base, pbi + kRowsDone, rows);
  std::atomic_thread_fence(std::memory_order_seq_cst);
}

}  // namespace

namespace street12 {

void InstallVp6Decoder() {
  static std::once_flag once;
  std::call_once(once, [] {
    if (REXCVAR_GET(street12_vp6_ffmpeg) == 0) return;
    ff_vp6_threads = {[](void (*work)(void*), void* arg) { return int(Helper::Get(Priority()).Start(work, arg)); },
                      [] { Helper::Get(Priority()).Finish(); },
                      [](int* v, int old) { Helper::Get(Priority()).Wait(v, old); },
                      [](int*) { Helper::Get(Priority()).Wake(); }, 0};
    auto* table = rex::system::kernel_state()->function_dispatcher();
    g_init_bool = table->GetFunction(kInitBool);
    g_parse_header = table->GetFunction(kParseHeader);
    g_release_instance = table->GetFunction(kReleaseInstance);
    g_row_job = table->GetFunction(kRowJob);
    if (!g_init_bool || !g_parse_header || !g_release_instance || !g_row_job || !table->SetFunction(kRowJob, &RowJob))
      REXLOG_WARN("[vp6] the game's movie decoder was not found: its own is kept");
    else
      REXLOG_INFO("[vp6] the movies' decoder: {}", REXCVAR_GET(street12_vp6_ffmpeg) == 2
                                                       ? "the game's, with FFmpeg's compared (street12_vp6_ffmpeg 2)"
                                                       : "FFmpeg's VP6 (street12_vp6_ffmpeg)");
  });
}

}  // namespace street12

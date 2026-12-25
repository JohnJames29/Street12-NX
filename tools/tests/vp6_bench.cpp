// street12-nx (2026-12-24): times FFmpeg's VP6 decoder on the game's movies and checks that the row decoder
// (vp6_rows.h) gives the same pictures as FFmpeg's own loop. Three passes a movie: FFmpeg's loop, rows on one thread,
// rows with the helper. PC: vp6_bench <movie.vp6> [pictures]. Switch: reads sdmc:/switch/vp6bench/{1,2}.vp6 and
// writes result.txt there. Links the build's libavcodec and libavutil.
#include "../../app/src/cpu/street12_vp6_helper.h"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavutil/frame.h>
#include <libavutil/log.h>
struct FFVp6Threads {
  int (*start)(void (*)(void*), void*);
  void (*finish)();
  void (*wait)(int*, int);
  void (*wake)(int*);
  int off;
};
extern FFVp6Threads ff_vp6_threads;
}
#ifdef __SWITCH__
#include <malloc.h>
#include <sys/reent.h>
extern "C" {  // the application's own in the game (sdk/switch_compat)
int posix_memalign(void** p, size_t align, size_t size) { return (*p = memalign(align, size)) ? 0 : 12; }
alignas(16) u8 __nx_exception_stack[0x8000];
u64 __nx_exception_stack_size = sizeof(__nx_exception_stack);
extern char __start__[];
void __libnx_exception_handler(ThreadExceptionDump* e) {
  if (FILE* f = std::fopen("sdmc:/switch/vp6bench/crash.txt", "w")) {
    std::fprintf(f, "error %x pc image+0x%lx lr image+0x%lx far %lx sp %lx\n", e->error_desc, e->pc.x - u64(__start__),
                 e->lr.x - u64(__start__), e->far.x, e->sp.x);
    for (int i = 0; i < 29; ++i) std::fprintf(f, "x%d %lx\n", i, e->cpu_gprs[i].x);
    std::fclose(f);
  }
  svcExitProcess();
}
int _getentropy_r(struct _reent*, void* p, size_t n) { return randomGet(p, n), 0; }
}
#endif
using street12::vp6::Helper;
constexpr int kPriority = 0x2B;
static FILE* out = stdout;

static bool Bench(const char* path, int most) {
  FILE* f = std::fopen(path, "rb");
  if (!f) return false;
  std::vector<uint8_t> d(size_t(80) << 20);
  d.resize(std::fread(d.data(), 1, d.size(), f));
  std::fclose(f);
  std::vector<std::pair<size_t, int>> pictures;
  for (size_t i = 0; i + 8 <= d.size() && int(pictures.size()) < most;) {
    uint32_t size;
    std::memcpy(&size, &d[i + 4], 4);
    if (size < 8) break;
    if ((!std::memcmp(&d[i], "MV0K", 4) || !std::memcmp(&d[i], "MV0F", 4)) && i + size <= d.size())
      pictures.push_back({i + 8, int(size - 8)});
    i += size;
  }
  std::vector<uint64_t> hashes;
  bool same = true;
  for (int pass = 0; pass < 3; ++pass) {
    ff_vp6_threads = {};
    ff_vp6_threads.off = pass == 0;
    if (pass == 2)
      ff_vp6_threads = {[](void (*w)(void*), void* a) { return int(Helper::Get(kPriority).Start(w, a)); },
                        [] { Helper::Get(kPriority).Finish(); },
                        [](int* v, int old) { Helper::Get(kPriority).Wait(v, old); },
                        [](int*) { Helper::Get(kPriority).Wake(); }, 0};
    AVCodecContext* c = avcodec_alloc_context3(avcodec_find_decoder(AV_CODEC_ID_VP6F));
    c->thread_count = 1;
    if (const int e = avcodec_open2(c, c->codec, nullptr); e < 0) {
      std::fprintf(out, "avcodec_open2: %d\n", e);
      return false;
    }
    AVPacket* p = av_packet_alloc();
    AVFrame* fr = av_frame_alloc();
    double sum = 0, worst = 0;
    int n = 0, failed = 0, differ = 0;
    for (auto [at, size] : pictures) {
      p->data = &d[at];
      p->size = size;
      const auto t0 = std::chrono::steady_clock::now();
      const bool ok = avcodec_send_packet(c, p) >= 0 && avcodec_receive_frame(c, fr) >= 0;
      const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
      sum += ms;
      worst = ms > worst ? ms : worst;
      uint64_t h = 1469598103934665603ull;
      if (!ok) ++failed;
      else
        for (int k = 0; k < 3; ++k)
          for (int y = 0; y < (k ? fr->height / 2 : fr->height); ++y)
            for (int x = 0; x < (k ? fr->width / 2 : fr->width); x += 8) {
              uint64_t v;
              std::memcpy(&v, fr->data[k] + ptrdiff_t(y) * fr->linesize[k] + x, 8);
              h = (h ^ v) * 1099511628211ull;
              h ^= h >> 29;
            }
      if (pass == 0) hashes.push_back(h);
      else if (hashes[n] != h) ++differ;
      ++n;
    }
    same = same && !failed && !differ;
    std::fprintf(out, "%s: %s: %d pictures, %.2f ms each (worst %.2f), %d failed, %d differ\n", path,
                 pass == 0 ? "FFmpeg's loop" : pass == 1 ? "rows, one thread" : "rows, helper", n, sum / (n ? n : 1), worst,
                 failed, differ);
    std::fflush(out);
    p->data = nullptr;
    p->size = 0;
    av_packet_free(&p);
    av_frame_free(&fr);
    avcodec_free_context(&c);
  }
  return same;
}

int main(int argc, char** argv) {
#ifdef __SWITCH__
  (void)argc, (void)argv;
  svcSetThreadPriority(CUR_THREAD_HANDLE, kPriority);
  std::remove("sdmc:/switch/vp6bench/done.txt");
  out = std::fopen("sdmc:/switch/vp6bench/result.txt", "w");
  if (!out) return 1;
  std::freopen("sdmc:/switch/vp6bench/stderr.txt", "w", stderr);
  Bench("sdmc:/switch/vp6bench/1.vp6", 240);
  Bench("sdmc:/switch/vp6bench/2.vp6", 240);
  std::fclose(out);
  std::fclose(std::fopen("sdmc:/switch/vp6bench/done.txt", "w"));
  return 0;
#else
  bool same = true;
  const int most = argc > 2 ? std::atoi(argv[2]) : 1 << 30;
  if (argc > 1) same = Bench(argv[1], most);
  return same ? 0 : 1;
#endif
}

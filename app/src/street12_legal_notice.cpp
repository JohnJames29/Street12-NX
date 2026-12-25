// street12-nx: CRT channel-flip bootup & legal notice screen faithfully recreating
// Street12-nx_Legal_Screen.html (STREET12 preset) natively via ImGui + synced procedural
// 48 kHz stereo TV Sound FX audio, with zero skip buttons and background game initialization.
#include "street12_legal_notice.h"

#include <algorithm>
#include <atomic>
#include <cfloat>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include <imgui.h>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/platform.h>
#include <rex/ui/imgui_dialog.h>
#include <rex/ui/imgui_drawer.h>

#if REX_PLATFORM_SWITCH
#include <malloc.h>
#include <switch.h>
#else
#include <SDL3/SDL.h>
#endif

#include "street12_notice_fonts.h"

REXCVAR_DEFINE_BOOL(street12_legal_notice, true, "Street12",
                    "The 8 s CRT bootup & legal notice screen with TV sound FX before the game starts "
                    "(unskippable; game initializes in the background). false: none")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

REXCVAR_DECLARE(bool, audio_mute);

namespace street12 {
namespace {

constexpr double kPi = 3.14159265358979323846;

// Reference logical dimensions (matches Street12-nx_Legal_Screen.html).
constexpr float kOutW = 1280.0f;
constexpr float kOutH = 720.0f;

// Centered 4:3 CRT glass tube inside slim matte charcoal bezel.
constexpr float kTubeW = 896.0f;
constexpr float kTubeH = 672.0f;
constexpr float kTubeX = (kOutW - kTubeW) * 0.5f;  // 192
constexpr float kTubeY = 18.0f;
constexpr float kTubeR = 26.0f;

constexpr float kBezelPadX = 28.0f;
constexpr float kBezelPadTop = 16.0f;
constexpr float kBezelPadBot = 30.0f;
constexpr float kBezelX = kTubeX - kBezelPadX;
constexpr float kBezelY = kTubeY - kBezelPadTop;
constexpr float kBezelW = kTubeW + kBezelPadX * 2.0f;
constexpr float kBezelH = kTubeH + kBezelPadTop + kBezelPadBot;
constexpr float kBezelR = 20.0f;

// Exact 8.00 s timeline (Street12-nx_Legal_Screen.html lines 464-469).
constexpr double kTOnEnd = 0.55;
constexpr double kTCh2End = 2.05;
constexpr double kTFlip1 = 2.40;
constexpr double kTCh3End = 4.00;
constexpr double kTFlip2 = 4.35;
constexpr double kTotal = 8.00;
constexpr double kNeverShownSeconds = 20.0;

// STREET12 preset copy (exact match to Street12-nx_Legal_Screen.html lines 491-498 & 1044-1097).
const char* const kIntroLine = "This port is brought to you by";
const char* const kCreator = "JohnJames29";
const char* const kLegalHeader = "LEGAL NOTICE";
const char* const kFreeBanner = "STREET12-NX IS FREE AND NOT FOR SALE.";
const char* const kScamBanner = "IF YOU PAID FOR THIS PORT, YOU GOT SCAMMED.";
const char* const kPara1 =
    "FIFA Street is the intellectual property of Electronic Arts and its respective rights holders.";
const char* const kPara2 =
    "STREET12-NX is an unofficial, fan-made Nintendo Switch port. This project is not affiliated with, "
    "authorized by, or endorsed by Nintendo, Electronic Arts, or the original game's rights holders.";
const char* const kPara3 =
    "Users must supply their own lawfully obtained original game files and comply with applicable "
    "copyright laws. All trademarks, assets, and content belong to their respective owners.";

struct Fonts {
  ImFont* bold_lg = nullptr;   // 76 px (CH 03 creator)
  ImFont* bold_md = nullptr;   // 31 px (amber / red banners)
  ImFont* medium = nullptr;    // 32 px (CH 02 intro line)
  ImFont* regular = nullptr;   // 21 px (CH 04 body)
  ImFont* mono = nullptr;      // 28 px (OSD / LEGAL NOTICE)
};
Fonts g_fonts[2];  // [0] 720p, [1] 1080p

enum class Phase { kWaiting, kShowing, kDone };
std::atomic<Phase> g_phase{Phase::kWaiting};
std::atomic<bool> g_drawn_once{false};

std::thread g_audio_thread;
std::atomic<bool> g_audio_started{false};
std::atomic<bool> g_audio_stop{false};
std::atomic<bool> g_audio_done{true};

double Seconds(std::chrono::steady_clock::time_point from) {
  return std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count();
}

float Clamp01(float v) { return std::max(0.0f, std::min(1.0f, v)); }
float Norm(double t, double a, double b) { return Clamp01(float((t - a) / (b - a))); }
float EaseOutCubic(float x) {
  const float m = 1.0f - x;
  return 1.0f - m * m * m;
}
float EaseOutQuint(float x) {
  const float m = 1.0f - x;
  return 1.0f - m * m * m * m * m;
}

uint32_t XorShift32(uint32_t& state) {
  uint32_t x = state ? state : 0x6D2B79F5u;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  state = x;
  return x;
}

ImU32 Rgba(int r, int g, int b, float a) {
  return IM_COL32(r, g, b, int(std::lround(Clamp01(a) * 255.0f)));
}

// =============================================================================
// Procedural 48 kHz Stereo TV Sound FX (matches HTML lines 749-840)
// =============================================================================
constexpr uint32_t kAudioRate = 48000;
constexpr uint32_t kTotalAudioFrames = uint32_t(kAudioRate * kTotal);  // 384,000

struct BiquadBP {
  double b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
  double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
  void Init(double fs, double fc, double q) {
    const double w0 = 2.0 * kPi * fc / fs;
    const double alpha = std::sin(w0) / (2.0 * q);
    const double cs = std::cos(w0);
    const double a0 = 1.0 + alpha;
    b0 = alpha / a0;
    b1 = 0.0;
    b2 = -alpha / a0;
    a1 = (-2.0 * cs) / a0;
    a2 = (1.0 - alpha) / a0;
    x1 = x2 = y1 = y2 = 0.0;
  }
  double Process(double x) {
    const double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
    x2 = x1; x1 = x;
    y2 = y1; y1 = y;
    return y;
  }
};

struct BootSynth {
  double phase_thump = 0.0;
  double phase_chime = 0.0;
  double phase_click[2] = {0.0, 0.0};
  BiquadBP bp[2];
  uint32_t rng = 0x5120BEEFu;

  BootSynth() {
    bp[0].Init(double(kAudioRate), 2200.0, 0.7);
    bp[1].Init(double(kAudioRate), 2200.0, 0.7);
  }

  void Render(int16_t* dst_stereo, uint32_t start_frame, uint32_t frame_count) {
    constexpr double kInvRate = 1.0 / double(kAudioRate);
    constexpr double kMasterGain = 2.4;
    for (uint32_t i = 0; i < frame_count; ++i) {
      const double t = double(start_frame + i) * kInvRate;
      double s = 0.0;

      // Event 1: power-on at t = 0.01 s (degauss thump + subtle low chime).
      if (t >= 0.01 && t < 0.60) {
        const double lt = t - 0.01;
        // Triangle thump: 125 Hz -> 38 Hz over 0.22 s, gain 0.11 -> 0.0001 over 0.24 s.
        if (lt < 0.26) {
          const double f = lt < 0.22 ? 125.0 * std::pow(38.0 / 125.0, lt / 0.22) : 38.0;
          phase_thump += f * kInvRate;
          const double frac = phase_thump - std::floor(phase_thump);
          const double tri = 4.0 * std::fabs(frac - 0.5) - 1.0;
          const double env = lt < 0.24 ? 0.11 * std::pow(0.0001 / 0.11, lt / 0.24) : 0.0;
          s += tri * env;
        }
        // Sine chime at +0.08 s (220 Hz, ramp up 0.06 s, exp decay to +0.55 s).
        if (lt >= 0.08 && lt < 0.58) {
          const double ct = lt - 0.08;
          phase_chime += 220.0 * kInvRate;
          const double sine = std::sin(2.0 * kPi * phase_chime);
          double env = 0.0;
          if (ct < 0.06) {
            env = 0.0001 + (0.032 - 0.0001) * (ct / 0.06);
          } else if (ct < 0.47) {
            env = 0.032 * std::pow(0.0001 / 0.032, (ct - 0.06) / 0.41);
          }
          s += sine * env;
        }
      }

      // Events 2 & 3: channel flips at t = 2.05 s and t = 4.00 s.
      const double flip_starts[2] = {kTCh2End, kTCh3End};
      for (int k = 0; k < 2; ++k) {
        const double lt = t - flip_starts[k];
        if (lt >= 0.0 && lt < 0.20) {
          // Square tuner click: 1600 Hz -> 240 Hz over 0.02 s, gain 0.05 -> 0.0001 over 0.024 s.
          if (lt < 0.028) {
            const double f = lt < 0.02 ? 1600.0 * std::pow(240.0 / 1600.0, lt / 0.02) : 240.0;
            phase_click[k] += f * kInvRate;
            const double sq = (phase_click[k] - std::floor(phase_click[k])) < 0.5 ? 1.0 : -1.0;
            const double env = lt < 0.024 ? 0.05 * std::pow(0.0001 / 0.05, lt / 0.024) : 0.0;
            s += sq * env;
          }
          // Bandpass analog snow burst (~0.19 s).
          if (lt < 0.19) {
            const double u = lt / 0.19;
            const double white = (double(XorShift32(rng)) / 2147483647.5) - 1.0;
            const double w_env = std::sin(u * kPi);
            const double filt = bp[k].Process(white * w_env);
            const double g = 0.075 * std::pow(0.0001 / 0.075, u);
            s += filt * g;
          }
        }
      }

      const double out = std::tanh(s * kMasterGain);
      const int16_t pcm = int16_t(std::lrint(std::clamp(out, -1.0, 1.0) * 32767.0));
      dst_stereo[i * 2 + 0] = pcm;
      dst_stereo[i * 2 + 1] = pcm;
    }
  }
};

void RunBootAudioThread() {
#if REX_PLATFORM_SWITCH
  constexpr uint32_t kBufFrames = 1024;
  constexpr uint32_t kBufCount = 3;
  constexpr uint32_t kBufBytes = kBufFrames * 2 * sizeof(int16_t);
  constexpr uint32_t kBufAlloc = (kBufBytes + 0xFFFu) & ~0xFFFu;

  Result rc = audoutInitialize();
  if (R_FAILED(rc)) {
    REXLOG_WARN("[street12] boot audio: audoutInitialize failed (0x{:08X}), continuing silent", unsigned(rc));
    g_audio_done.store(true, std::memory_order_release);
    return;
  }
  if (audoutGetSampleRate() != kAudioRate || audoutGetChannelCount() != 2 ||
      audoutGetPcmFormat() != PcmFormat_Int16) {
    REXLOG_WARN("[street12] boot audio: unexpected audout format ({} Hz, {} ch, fmt {})",
                audoutGetSampleRate(), audoutGetChannelCount(), int(audoutGetPcmFormat()));
    audoutExit();
    g_audio_done.store(true, std::memory_order_release);
    return;
  }
  AudioOutBuffer bufs[kBufCount]{};
  int16_t* pcm[kBufCount]{};
  for (uint32_t i = 0; i < kBufCount; ++i) {
    pcm[i] = static_cast<int16_t*>(memalign(0x1000, kBufAlloc));
    if (!pcm[i]) {
      for (uint32_t j = 0; j < i; ++j) std::free(pcm[j]);
      audoutExit();
      g_audio_done.store(true, std::memory_order_release);
      return;
    }
    std::memset(pcm[i], 0, kBufAlloc);
    bufs[i].next = nullptr;
    bufs[i].buffer = pcm[i];
    bufs[i].buffer_size = kBufAlloc;
    bufs[i].data_size = kBufBytes;
    bufs[i].data_offset = 0;
  }
  rc = audoutStartAudioOut();
  if (R_FAILED(rc)) {
    REXLOG_WARN("[street12] boot audio: audoutStartAudioOut failed (0x{:08X})", unsigned(rc));
    for (uint32_t i = 0; i < kBufCount; ++i) std::free(pcm[i]);
    audoutExit();
    g_audio_done.store(true, std::memory_order_release);
    return;
  }

  REXLOG_INFO("[street12] boot audio started (48 kHz stereo, 8.00 s)");
  BootSynth synth;
  uint32_t cursor = 0;
  uint32_t in_flight = 0;

  auto fill_and_append = [&](uint32_t idx) -> bool {
    if (cursor >= kTotalAudioFrames || g_audio_stop.load(std::memory_order_acquire)) {
      return false;
    }
    const uint32_t take = std::min<uint32_t>(kBufFrames, kTotalAudioFrames - cursor);
    synth.Render(pcm[idx], cursor, take);
    if (take < kBufFrames) {
      std::memset(pcm[idx] + take * 2, 0, (kBufFrames - take) * 2 * sizeof(int16_t));
    }
    cursor += take;
    bufs[idx].data_size = kBufBytes;
    bufs[idx].data_offset = 0;
    if (R_SUCCEEDED(audoutAppendAudioOutBuffer(&bufs[idx]))) {
      ++in_flight;
      return true;
    }
    return false;
  };

  for (uint32_t i = 0; i < kBufCount; ++i) {
    fill_and_append(i);
  }
  while (in_flight > 0 && !g_audio_stop.load(std::memory_order_acquire)) {
    AudioOutBuffer* rel = nullptr;
    u32 count = 0;
    if (R_FAILED(audoutWaitPlayFinish(&rel, &count, 100'000'000ull))) {
      break;
    }
    while (rel && count) {
      if (in_flight > 0) --in_flight;
      const ptrdiff_t idx = rel - bufs;
      if (idx >= 0 && idx < ptrdiff_t(kBufCount)) {
        fill_and_append(uint32_t(idx));
      }
      rel = nullptr;
      count = 0;
      if (R_FAILED(audoutGetReleasedAudioOutBuffer(&rel, &count))) break;
    }
  }
  audoutStopAudioOut();
  audoutExit();
  for (uint32_t i = 0; i < kBufCount; ++i) std::free(pcm[i]);
  REXLOG_INFO("[street12] boot audio closed cleanly ({:.2f} s rendered)", double(cursor) / double(kAudioRate));
#else
  if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
    REXLOG_WARN("[street12] boot audio: SDL_InitSubSystem failed: {}", SDL_GetError());
    g_audio_done.store(true, std::memory_order_release);
    return;
  }
  SDL_AudioSpec spec{};
  spec.format = SDL_AUDIO_S16;
  spec.channels = 2;
  spec.freq = int(kAudioRate);
  SDL_AudioStream* stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
  if (!stream) {
    REXLOG_WARN("[street12] boot audio: SDL_OpenAudioDeviceStream failed: {}", SDL_GetError());
    g_audio_done.store(true, std::memory_order_release);
    return;
  }
  SDL_ResumeAudioStreamDevice(stream);
  REXLOG_INFO("[street12] boot audio started (SDL3, 48 kHz stereo, 8.00 s)");
  BootSynth synth;
  constexpr uint32_t kChunk = 2048;
  std::vector<int16_t> buf(kChunk * 2);
  uint32_t cursor = 0;
  while (cursor < kTotalAudioFrames && !g_audio_stop.load(std::memory_order_acquire)) {
    const uint32_t take = std::min<uint32_t>(kChunk, kTotalAudioFrames - cursor);
    synth.Render(buf.data(), cursor, take);
    SDL_PutAudioStreamData(stream, buf.data(), int(take * 2 * sizeof(int16_t)));
    cursor += take;
  }
  if (!g_audio_stop.load(std::memory_order_acquire)) {
    SDL_FlushAudioStream(stream);
    const auto limit = std::chrono::steady_clock::now() + std::chrono::milliseconds(8400);
    while (!g_audio_stop.load(std::memory_order_acquire) &&
           SDL_GetAudioStreamQueued(stream) > 0 &&
           std::chrono::steady_clock::now() < limit) {
      std::this_thread::sleep_for(std::chrono::milliseconds(15));
    }
  }
  SDL_DestroyAudioStream(stream);
  REXLOG_INFO("[street12] boot audio closed cleanly (SDL3, {:.2f} s rendered)", double(cursor) / double(kAudioRate));
#endif
  g_audio_done.store(true, std::memory_order_release);
}

void StartBootAudioOnce() {
  if (g_audio_started.exchange(true, std::memory_order_acq_rel)) return;
  if (REXCVAR_GET(audio_mute)) {
    g_audio_done.store(true, std::memory_order_release);
    return;
  }
  g_audio_stop.store(false, std::memory_order_release);
  g_audio_done.store(false, std::memory_order_release);
  g_audio_thread = std::thread(RunBootAudioThread);
}

// =============================================================================
// Drawing Helpers (1280x720 reference scaled to display size)
// =============================================================================
std::vector<std::string> Wrap(const char* text, ImFont* font, float px, float max_w) {
  std::vector<std::string> out;
  std::string line, word;
  auto measure = [&](const std::string& s) { return font->CalcTextSizeA(px, FLT_MAX, 0.0f, s.c_str()).x; };
  auto flush = [&] {
    if (word.empty()) return;
    const std::string cand = line.empty() ? word : line + " " + word;
    if (!line.empty() && measure(cand) > max_w) {
      out.push_back(line);
      line = word;
    } else {
      line = cand;
    }
    word.clear();
  };
  for (const char* p = text; *p; ++p) {
    if (*p == ' ') flush();
    else word += *p;
  }
  flush();
  if (!line.empty()) out.push_back(line);
  return out;
}

void CenteredText(ImDrawList* dl, ImFont* font, float px, float cx, float cy, ImU32 col, const char* text) {
  const ImVec2 sz = font->CalcTextSizeA(px, FLT_MAX, 0.0f, text);
  dl->AddText(font, px, ImVec2(std::floor(cx - sz.x * 0.5f), std::floor(cy - sz.y * 0.5f)), col, text);
}

void DrawGlowText(ImDrawList* dl, ImFont* font, float px, float cx, float cy, ImU32 col, ImU32 glow,
                  const char* text, float spread) {
  const ImVec2 sz = font->CalcTextSizeA(px, FLT_MAX, 0.0f, text);
  const float x = std::floor(cx - sz.x * 0.5f);
  const float y = std::floor(cy - sz.y * 0.5f);
  const float d = std::max(1.0f, spread);
  dl->AddText(font, px, ImVec2(x - d, y), glow, text);
  dl->AddText(font, px, ImVec2(x + d, y), glow, text);
  dl->AddText(font, px, ImVec2(x, y - d), glow, text);
  dl->AddText(font, px, ImVec2(x, y + d), glow, text);
  dl->AddText(font, px, ImVec2(x, y), col, text);
}

// Masks the 4 outer corners of a rounded rectangle with triangle fans (always convex-safe).
void MaskRoundedCorners(ImDrawList* dl, float x, float y, float w, float h, float r, ImU32 col) {
  constexpr int kSeg = 10;
  struct Corner { float cx, cy, ox, oy, a0, a1; };
  const Corner corners[4] = {
      {x + r,     y + r,     x,     y,     float(kPi),         float(kPi * 1.5)},
      {x + w - r, y + r,     x + w, y,     float(kPi * 1.5),   float(kPi * 2.0)},
      {x + w - r, y + h - r, x + w, y + h, 0.0f,               float(kPi * 0.5)},
      {x + r,     y + h - r, x,     y + h, float(kPi * 0.5),   float(kPi)},
  };
  for (const auto& c : corners) {
    ImVec2 pts[kSeg + 2];
    pts[0] = ImVec2(c.ox, c.oy);
    for (int i = 0; i <= kSeg; ++i) {
      const float a = c.a0 + (c.a1 - c.a0) * (float(i) / float(kSeg));
      pts[i + 1] = ImVec2(c.cx + std::cos(a) * r, c.cy + std::sin(a) * r);
    }
    dl->AddConvexPolyFilled(pts, kSeg + 2, col);
  }
}

void DrawRadialBg(ImDrawList* dl, float x, float y, float w, float h,
                  int r0, int g0, int b0, int r1, int g1, int b1, float r_inner_frac) {
  dl->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h), IM_COL32(r1, g1, b1, 255));
  const float cx = x + w * 0.5f;
  const float cy = y + h * 0.5f;
  const float max_rad = std::sqrt(w * w + h * h) * 0.5f;
  constexpr int kSteps = 10;
  for (int i = 0; i < kSteps; ++i) {
    const float u = 1.0f - float(i) / float(kSteps);
    const float rad = max_rad * (r_inner_frac + (1.0f - r_inner_frac) * u);
    const float k = 1.0f - u;
    const int r = int(r1 + (r0 - r1) * k);
    const int g = int(g1 + (g0 - g1) * k);
    const int b = int(b1 + (b0 - b1) * k);
    dl->AddCircleFilled(ImVec2(cx, cy), rad, IM_COL32(r, g, b, 255), 48);
  }
}

void DrawSnow(ImDrawList* dl, float x, float y, float w, float h, double t, float alpha, bool with_bar, float bar_pos) {
  if (alpha <= 0.005f) return;
  const float a = Clamp01(alpha);
  dl->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h), Rgba(110, 110, 110, a));

  constexpr int kCols = 80;
  constexpr int kRows = 48;
  const float cw = w / float(kCols);
  const float ch = h / float(kRows);
  uint32_t rng = uint32_t(std::floor(t * 30.0)) * 2654435761u ^ 0x9E3779B9u;
  for (int row = 0; row < kRows; ++row) {
    const float ry = y + float(row) * ch;
    for (int col = 0; col < kCols; ++col) {
      const uint32_t rv = XorShift32(rng) & 0xFFu;
      if (rv > 220u) {
        const int v = 215 + int(rv - 220u);
        const float rx = x + float(col) * cw;
        dl->AddRectFilled(ImVec2(rx, ry), ImVec2(rx + cw + 0.5f, ry + ch + 0.5f), Rgba(v, v, v, a));
      } else if (rv < 62u) {
        const int v = int(rv >> 1);
        const float rx = x + float(col) * cw;
        dl->AddRectFilled(ImVec2(rx, ry), ImVec2(rx + cw + 0.5f, ry + ch + 0.5f), Rgba(v, v, v, a));
      }
    }
  }

  if (with_bar) {
    const float by = y + bar_pos * (h + 120.0f) - 60.0f;
    const float half = h * (42.0f / kTubeH);
    dl->AddRectFilledMultiColor(ImVec2(x, by - half), ImVec2(x + w, by),
                                Rgba(0, 0, 0, 0.0f), Rgba(0, 0, 0, 0.0f),
                                Rgba(0, 0, 0, 0.72f * a), Rgba(0, 0, 0, 0.72f * a));
    dl->AddRectFilled(ImVec2(x, by - 2.0f), ImVec2(x + w, by + 2.0f), Rgba(255, 255, 255, 0.22f * a));
    dl->AddRectFilledMultiColor(ImVec2(x, by), ImVec2(x + w, by + half),
                                Rgba(0, 0, 0, 0.72f * a), Rgba(0, 0, 0, 0.72f * a),
                                Rgba(0, 0, 0, 0.0f), Rgba(0, 0, 0, 0.0f));
  }
}

void DrawChannelOSD(ImDrawList* dl, ImFont* mono, float tx, float ty, float tw, float s,
                    const char* label, double local_t, double max_hold) {
  if (local_t < 0.0 || local_t > max_hold) return;
  const float fade_in = local_t < 0.05 ? float(local_t / 0.05) : 1.0f;
  const float fade_out = local_t > max_hold - 0.22 ? float((max_hold - local_t) / 0.22) : 1.0f;
  const float alpha = Clamp01(std::min(fade_in, fade_out)) * 0.94f;
  const float px = 28.0f * s;
  const ImVec2 sz = mono->CalcTextSizeA(px, FLT_MAX, 0.0f, label);
  const float x = std::floor(tx + tw - 38.0f * s - sz.x);
  const float y = std::floor(ty + 30.0f * s);
  dl->AddText(mono, px, ImVec2(x + 2.0f * s, y + 2.0f * s), Rgba(0, 0, 0, 0.78f * alpha), label);
  dl->AddText(mono, px, ImVec2(x - 1.5f * s, y), Rgba(74, 222, 128, 0.28f * alpha), label);
  dl->AddText(mono, px, ImVec2(x + 1.5f * s, y), Rgba(74, 222, 128, 0.28f * alpha), label);
  dl->AddText(mono, px, ImVec2(x, y), Rgba(74, 222, 128, alpha), label);
}

class LegalNoticeDialog final : public rex::ui::ImGuiDialog {
 public:
  explicit LegalNoticeDialog(rex::ui::ImGuiDrawer* drawer) : ImGuiDialog(drawer) {}

  bool WantsFrame() const override {
    const Phase p = g_phase.load(std::memory_order_acquire);
    return p == Phase::kWaiting || p == Phase::kShowing;
  }

 protected:
  void OnDraw(ImGuiIO& io) override {
    Phase phase = g_phase.load(std::memory_order_acquire);
    if (phase == Phase::kDone) return;
    if (phase == Phase::kWaiting) {
      start_ = std::chrono::steady_clock::now();
      rex::ui::SetGameInputBlocked(true);
      StartBootAudioOnce();
      g_phase.store(phase = Phase::kShowing, std::memory_order_release);
      REXLOG_INFO("[street12] CRT bootup screen shown ({:.0f}x{:.0f}, 8.00 s, unskippable)",
                  io.DisplaySize.x, io.DisplaySize.y);
    }

    const double t = Seconds(start_);
    // Wait until full 8.00 s animation AND synced boot audio finish (hard cap +0.5 s safety).
    if (t >= kTotal) {
      const bool audio_finished = g_audio_done.load(std::memory_order_acquire);
      if (audio_finished || t >= kTotal + 0.5) {
        g_audio_stop.store(true, std::memory_order_release);
        if (g_audio_thread.joinable()) g_audio_thread.join();
        rex::ui::SetGameInputBlocked(false);
        g_phase.store(Phase::kDone, std::memory_order_release);
        REXLOG_INFO("[street12] CRT bootup screen done after {:.2f} s", t);
        DrawFullBlack(io);
        return;
      }
      DrawFullBlack(io);
      return;
    }

    DrawBootScreen(io, t);
    g_drawn_once.store(true, std::memory_order_release);
  }

 private:
  static ImDrawList* BeginFull(ImGuiIO& io, ImU32 bg) {
    ImGui::SetNextWindowPos(ImVec2(0, 0), ImGuiCond_Always);
    ImGui::SetNextWindowSize(io.DisplaySize, ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(1.0f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, bg);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin("##street12_legal_notice", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoBringToFrontOnFocus);
    return ImGui::GetWindowDrawList();
  }
  static void EndFull() {
    ImGui::End();
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor();
  }
  static void DrawFullBlack(ImGuiIO& io) {
    BeginFull(io, IM_COL32(0, 0, 0, 255));
    EndFull();
  }

  void DrawBootScreen(ImGuiIO& io, double t) {
    const float W = io.DisplaySize.x;
    const float H = io.DisplaySize.y;
    const float s = std::min(W / kOutW, H / kOutH);
    const float ox = (W - kOutW * s) * 0.5f;
    const float oy = (H - kOutH * s) * 0.5f;

    const Fonts& f = g_fonts[H > 900.0f ? 1 : 0];
    ImFont* fallback = ImGui::GetFont();
    ImFont* bold_lg = f.bold_lg ? f.bold_lg : fallback;
    ImFont* bold_md = f.bold_md ? f.bold_md : fallback;
    ImFont* medium = f.medium ? f.medium : fallback;
    ImFont* regular = f.regular ? f.regular : fallback;
    ImFont* mono = f.mono ? f.mono : fallback;

    const float tx = ox + kTubeX * s;
    const float ty = oy + kTubeY * s;
    const float tw = kTubeW * s;
    const float th = kTubeH * s;
    const float tr = kTubeR * s;

    const float bx = ox + kBezelX * s;
    const float by = oy + kBezelY * s;
    const float bw = kBezelW * s;
    const float bh = kBezelH * s;
    const float br = kBezelR * s;

    ImDrawList* dl = BeginFull(io, IM_COL32(4, 5, 7, 255));

    // 1. Dark matte room background.
    DrawRadialBg(dl, 0, 0, W, H, 12, 14, 19, 4, 5, 7, 0.25f);

    // 2. Matte charcoal CRT bezel + soft drop shadow.
    dl->AddRectFilled(ImVec2(bx - 12.0f * s, by + 4.0f * s), ImVec2(bx + bw + 12.0f * s, by + bh + 18.0f * s),
                      Rgba(0, 0, 0, 0.35f), br + 8.0f * s);
    dl->AddRectFilled(ImVec2(bx, by), ImVec2(bx + bw, by + bh), IM_COL32(24, 26, 31, 255), br);
    dl->AddRect(ImVec2(bx + 0.5f, by + 0.5f), ImVec2(bx + bw - 0.5f, by + bh - 0.5f),
                Rgba(255, 255, 255, 0.08f), br, 0, std::max(1.0f, s));

    // Recessed inner lip around the 4:3 glass opening.
    const float lip = 7.0f * s;
    dl->AddRectFilled(ImVec2(tx - lip, ty - lip), ImVec2(tx + tw + lip, ty + th + lip),
                      IM_COL32(12, 13, 16, 255), tr + 5.0f * s);
    dl->AddRect(ImVec2(tx - lip, ty - lip), ImVec2(tx + tw + lip, ty + th + lip),
                Rgba(255, 255, 255, 0.05f), tr + 5.0f * s, 0, std::max(1.0f, s));

    // Glowing red power LED in the lower-right bezel.
    const float led_x = bx + bw - 44.0f * s;
    const float led_y = ty + th + 16.0f * s;
    dl->AddCircleFilled(ImVec2(led_x, led_y), 4.5f * s, IM_COL32(9, 10, 12, 255), 16);
    dl->AddCircleFilled(ImVec2(led_x, led_y), 10.0f * s, Rgba(239, 68, 68, 0.16f), 20);
    dl->AddCircleFilled(ImVec2(led_x, led_y), 6.0f * s, Rgba(239, 68, 68, 0.36f), 16);
    dl->AddCircleFilled(ImVec2(led_x, led_y), 2.5f * s, IM_COL32(239, 68, 68, 255), 12);

    // 3. Clip to the 4:3 glass aperture and render active sequence beat.
    const bool is_flip = (t >= kTCh2End && t < kTFlip1) || (t >= kTCh3End && t < kTFlip2);
    const bool on_legal = t >= kTFlip2;
    float jitter_x = 0.0f;
    if (is_flip) {
      uint32_t jr = uint32_t(t * 240.0) * 1664525u + 1013904223u;
      jitter_x = (float(XorShift32(jr) & 0xFFu) / 255.0f - 0.5f) * 12.0f * s;
    }

    dl->PushClipRect(ImVec2(tx, ty), ImVec2(tx + tw, ty + th), true);
    dl->AddRectFilled(ImVec2(tx, ty), ImVec2(tx + tw, ty + th), IM_COL32(0, 0, 0, 255));

    const float jtx = tx + jitter_x;
    if (t < kTOnEnd) {
      // 0.00 - 0.55 s: dot -> horizontal beam -> vertical snow expansion
      if (t < 0.12) {
        const float dp = EaseOutCubic(Norm(t, 0.0, 0.12));
        const float rad = (3.0f + dp * 6.0f) * s;
        dl->AddCircleFilled(ImVec2(tx + tw * 0.5f, ty + th * 0.5f), rad * 2.6f, Rgba(226, 232, 240, 0.18f), 24);
        dl->AddCircleFilled(ImVec2(tx + tw * 0.5f, ty + th * 0.5f), rad * 1.6f, Rgba(226, 232, 240, 0.40f), 24);
        dl->AddCircleFilled(ImVec2(tx + tw * 0.5f, ty + th * 0.5f), rad, IM_COL32(255, 255, 255, 255), 24);
      } else if (t < 0.32) {
        const float hp = EaseOutQuint(Norm(t, 0.12, 0.32));
        const float b_w = std::max(16.0f * s, tw * hp);
        const float b_h = (3.0f + (1.0f - hp) * 5.0f) * s;
        const float x0 = tx + (tw - b_w) * 0.5f;
        const float y0 = ty + (th - b_h) * 0.5f;
        dl->AddRectFilled(ImVec2(x0, y0 - 6.0f * s), ImVec2(x0 + b_w, y0 + b_h + 6.0f * s), Rgba(203, 213, 225, 0.18f));
        dl->AddRectFilled(ImVec2(x0, y0 - 2.0f * s), ImVec2(x0 + b_w, y0 + b_h + 2.0f * s), Rgba(203, 213, 225, 0.42f));
        dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + b_w, y0 + b_h), IM_COL32(255, 255, 255, 255));
      } else {
        const float vp = EaseOutCubic(Norm(t, 0.32, kTOnEnd));
        const float h_open = std::max(6.0f * s, th * vp);
        const float top_y = ty + (th - h_open) * 0.5f;
        dl->PushClipRect(ImVec2(tx, top_y), ImVec2(tx + tw, top_y + h_open), true);
        DrawSnow(dl, tx, ty, tw, th, t, 0.88f, true, Norm(t, 0.32, kTOnEnd));
        const float flash = std::max(0.0f, 1.0f - Norm(t, 0.32, 0.44)) * 0.45f;
        if (flash > 0.01f) {
          dl->AddRectFilled(ImVec2(tx, top_y), ImVec2(tx + tw, top_y + h_open), Rgba(255, 255, 255, flash));
        }
        dl->PopClipRect();
      }
    } else if (t < kTCh2End) {
      // CH 02: Intro line
      const double local_t = t - kTOnEnd;
      DrawRadialBg(dl, tx, ty, tw, th, 16, 18, 24, 6, 7, 10, 0.12f);
      if (local_t < 0.16) {
        DrawSnow(dl, tx, ty, tw, th, t, float(1.0 - local_t / 0.16) * 0.30f, false, 0.0f);
      }
      const float alpha = Clamp01(EaseOutCubic(Norm(local_t, 0.08, 0.42)) * (1.0f - Norm(t, kTCh2End - 0.22, kTCh2End)));
      const float px = 32.0f * s;
      const auto lines = Wrap(kIntroLine, medium, px, tw - 140.0f * s);
      float y = ty + th * 0.5f - (float(lines.size() - 1) * 42.0f * s) * 0.5f;
      for (const auto& line : lines) {
        CenteredText(dl, medium, px, tx + tw * 0.5f, y, Rgba(226, 232, 240, alpha), line.c_str());
        y += 42.0f * s;
      }
      DrawChannelOSD(dl, mono, tx, ty, tw, s, "CH 02", local_t, 1.25);
    } else if (is_flip) {
      // Channel flip snow + rolling sync bar + mid-flash
      const double start = (t < kTFlip1) ? kTCh2End : kTCh3End;
      const double end = (t < kTFlip1) ? kTFlip1 : kTFlip2;
      const float p = Norm(t, start, end);
      dl->AddRectFilled(ImVec2(tx, ty), ImVec2(tx + tw, ty + th), IM_COL32(9, 10, 13, 255));
      DrawSnow(dl, jtx, ty, tw, th, t, 0.78f + std::sin(p * float(kPi)) * 0.22f, true, p * 1.45f);
      const float sp = std::sin(p * float(kPi));
      const float mid_flash = sp * sp * sp * sp * 0.24f;
      if (mid_flash > 0.01f) {
        dl->AddRectFilled(ImVec2(tx, ty), ImVec2(tx + tw, ty + th), Rgba(255, 255, 255, mid_flash));
      }
    } else if (t < kTCh3End) {
      // CH 03: Creator wordmark
      const double local_t = t - kTFlip1;
      DrawRadialBg(dl, tx, ty, tw, th, 17, 20, 28, 6, 7, 10, 0.12f);
      if (local_t < 0.14) {
        DrawSnow(dl, tx, ty, tw, th, t, float(1.0 - local_t / 0.14) * 0.26f, false, 0.0f);
      }
      const float alpha = Clamp01(EaseOutCubic(Norm(local_t, 0.08, 0.38)) * (1.0f - Norm(t, kTCh3End - 0.22, kTCh3End)));
      const float scale = 0.98f + 0.02f * EaseOutCubic(Norm(local_t, 0.08, 0.65));
      DrawGlowText(dl, bold_lg, 76.0f * s * scale, tx + tw * 0.5f, ty + th * 0.5f,
                   Rgba(255, 255, 255, alpha), Rgba(226, 232, 240, 0.14f * alpha), kCreator, 2.0f * s);
      DrawChannelOSD(dl, mono, tx, ty, tw, s, "CH 03", local_t, 1.30);
    } else {
      // CH 04: Legal Notice (Legal Readability Lock active)
      const double local_t = t - kTFlip2;
      const double dur = kTotal - kTFlip2;
      dl->AddRectFilled(ImVec2(tx, ty), ImVec2(tx + tw, ty + th), IM_COL32(7, 8, 11, 255));
      const float alpha = Clamp01(EaseOutCubic(Norm(local_t, 0.04, 0.22)) * (1.0f - Norm(t, kTotal - 0.16, kTotal)));

      // 1. Calm header
      CenteredText(dl, mono, 22.0f * s, tx + tw * 0.5f, ty + 74.0f * s, Rgba(226, 232, 240, 0.85f * alpha), kLegalHeader);

      // 2. Amber banner
      const float free_px = 31.0f * s;
      const float free_tw = bold_md->CalcTextSizeA(free_px, FLT_MAX, 0.0f, kFreeBanner).x;
      const float pill_w = std::min(tw - 84.0f * s, std::max(660.0f * s, free_tw + 64.0f * s));
      const float pill_h = 66.0f * s;
      const float pill_x = tx + (tw - pill_w) * 0.5f;
      const float pill_y = ty + 122.0f * s;
      dl->AddRectFilled(ImVec2(pill_x, pill_y), ImVec2(pill_x + pill_w, pill_y + pill_h),
                        Rgba(250, 204, 21, 0.15f * alpha), 12.0f * s);
      dl->AddRect(ImVec2(pill_x, pill_y), ImVec2(pill_x + pill_w, pill_y + pill_h),
                  Rgba(250, 204, 21, alpha), 12.0f * s, 0, 3.0f * s);
      CenteredText(dl, bold_md, free_px, tx + tw * 0.5f, pill_y + pill_h * 0.5f + 1.0f * s,
                   Rgba(253, 224, 71, alpha), kFreeBanner);

      // 3. Red banner
      const float scam_px = 27.0f * s;
      const float scam_tw = bold_md->CalcTextSizeA(scam_px, FLT_MAX, 0.0f, kScamBanner).x;
      const float scam_w = std::min(tw - 84.0f * s, std::max(660.0f * s, scam_tw + 54.0f * s));
      const float scam_h = 60.0f * s;
      const float scam_x = tx + (tw - scam_w) * 0.5f;
      const float scam_y = ty + 204.0f * s;
      dl->AddRectFilled(ImVec2(scam_x, scam_y), ImVec2(scam_x + scam_w, scam_y + scam_h),
                        Rgba(239, 68, 68, 0.14f * alpha), 12.0f * s);
      dl->AddRect(ImVec2(scam_x, scam_y), ImVec2(scam_x + scam_w, scam_y + scam_h),
                  Rgba(239, 68, 68, alpha), 12.0f * s, 0, 3.0f * s);
      CenteredText(dl, bold_md, scam_px, tx + tw * 0.5f, scam_y + scam_h * 0.5f + 1.0f * s,
                   Rgba(252, 165, 165, alpha), kScamBanner);

      // Divider rule
      dl->AddRectFilled(ImVec2(tx + 110.0f * s, ty + 294.0f * s),
                        ImVec2(tx + tw - 110.0f * s, ty + 294.0f * s + std::max(1.0f, s)),
                        Rgba(255, 255, 255, 0.14f * alpha));

      // 4. Legal body paragraphs
      const float body_px = 21.0f * s;
      const float max_w = tw - 116.0f * s;
      const char* paras[3] = {kPara1, kPara2, kPara3};
      float y = ty + 338.0f * s;
      for (int b = 0; b < 3; ++b) {
        const auto lines = Wrap(paras[b], regular, body_px, max_w);
        for (const auto& line : lines) {
          CenteredText(dl, regular, body_px, tx + tw * 0.5f, y, Rgba(226, 232, 240, alpha), line.c_str());
          y += 29.0f * s;
        }
        y += 18.0f * s;
      }

      // Bottom yellow progress hairline
      const float p = Clamp01(float(local_t / dur));
      const float bar_x = tx + 48.0f * s;
      const float bar_y = ty + th - 22.0f * s;
      const float bar_w = tw - 96.0f * s;
      const float bar_h = std::max(2.0f, 4.0f * s);
      dl->AddRectFilled(ImVec2(bar_x, bar_y), ImVec2(bar_x + bar_w, bar_y + bar_h),
                        Rgba(255, 255, 255, 0.12f * alpha));
      dl->AddRectFilled(ImVec2(bar_x, bar_y), ImVec2(bar_x + std::round(bar_w * p), bar_y + bar_h),
                        Rgba(250, 204, 21, alpha));

      DrawChannelOSD(dl, mono, tx, ty, tw, s, "CH 04", local_t, 1.35);
    }

    // 4. CRT finishing pass: subtle scanlines, faint aperture grille, top-left glass sheen, rounded vignette.
    const float scan_alpha = on_legal ? 0.08f : (is_flip ? 0.22f : 0.16f);
    const ImU32 scan_col = Rgba(0, 0, 0, scan_alpha);
    const float scan_step = 3.0f * s;
    const float scan_h = std::max(1.0f, s);
    for (float y = ty + s; y < ty + th; y += scan_step) {
      dl->AddRectFilled(ImVec2(tx, y), ImVec2(tx + tw, y + scan_h), scan_col);
    }
    const float grille_alpha = on_legal ? 0.01f : 0.025f;
    const ImU32 grille_col = Rgba(255, 255, 255, grille_alpha);
    const float grille_step = 6.0f * s;
    for (float x = tx; x < tx + tw; x += grille_step) {
      dl->AddRectFilled(ImVec2(x, ty), ImVec2(x + scan_h, ty + th), grille_col);
    }
    // Top-left curved glass sheen
    dl->AddRectFilledMultiColor(ImVec2(tx, ty), ImVec2(tx + tw * 0.55f, ty + th * 0.42f),
                                Rgba(255, 255, 255, 0.045f), Rgba(255, 255, 255, 0.010f),
                                Rgba(255, 255, 255, 0.0f), Rgba(255, 255, 255, 0.010f));
    // Edge phosphor vignette (soft top/bottom/left/right darkening)
    const float vx = tw * 0.18f;
    const float vy = th * 0.18f;
    dl->AddRectFilledMultiColor(ImVec2(tx, ty), ImVec2(tx + tw, ty + vy),
                                Rgba(0, 0, 0, 0.42f), Rgba(0, 0, 0, 0.42f),
                                Rgba(0, 0, 0, 0.0f), Rgba(0, 0, 0, 0.0f));
    dl->AddRectFilledMultiColor(ImVec2(tx, ty + th - vy), ImVec2(tx + tw, ty + th),
                                Rgba(0, 0, 0, 0.0f), Rgba(0, 0, 0, 0.0f),
                                Rgba(0, 0, 0, 0.48f), Rgba(0, 0, 0, 0.48f));
    dl->AddRectFilledMultiColor(ImVec2(tx, ty), ImVec2(tx + vx, ty + th),
                                Rgba(0, 0, 0, 0.36f), Rgba(0, 0, 0, 0.0f),
                                Rgba(0, 0, 0, 0.0f), Rgba(0, 0, 0, 0.36f));
    dl->AddRectFilledMultiColor(ImVec2(tx + tw - vx, ty), ImVec2(tx + tw, ty + th),
                                Rgba(0, 0, 0, 0.0f), Rgba(0, 0, 0, 0.36f),
                                Rgba(0, 0, 0, 0.36f), Rgba(0, 0, 0, 0.0f));

    // Rounded glass aperture corner masks + recessed inner shadow ring.
    MaskRoundedCorners(dl, tx, ty, tw, th, tr, IM_COL32(12, 13, 16, 255));
    dl->AddRect(ImVec2(tx + s, ty + s), ImVec2(tx + tw - s, ty + th - s),
                Rgba(0, 0, 0, 0.82f), tr, 0, 8.0f * s);
    dl->PopClipRect();

    EndFull();
  }

  std::chrono::steady_clock::time_point start_{};
};

}  // namespace

void AddLegalNoticeFonts(ImFontAtlas* atlas) {
  if (!atlas || !REXCVAR_GET(street12_legal_notice)) return;
  static const ImWchar kRanges[] = {0x0020, 0x007E, 0};
  for (int i = 0; i < 2; ++i) {
    const float scale = i == 0 ? 1.0f : 1.5f;
    ImFontConfig cfg;
    cfg.FontDataOwnedByAtlas = false;
    cfg.PixelSnapH = true;

    cfg.OversampleH = 1;
    g_fonts[i].bold_lg = atlas->AddFontFromMemoryTTF(const_cast<unsigned char*>(kNoticeFontRobotoBold),
                                                     int(sizeof(kNoticeFontRobotoBold)), 76.0f * scale, &cfg,
                                                     kRanges);
    cfg.OversampleH = 2;
    g_fonts[i].bold_md = atlas->AddFontFromMemoryTTF(const_cast<unsigned char*>(kNoticeFontRobotoBold),
                                                     int(sizeof(kNoticeFontRobotoBold)), 31.0f * scale, &cfg,
                                                     kRanges);
    g_fonts[i].medium = atlas->AddFontFromMemoryTTF(const_cast<unsigned char*>(kNoticeFontRobotoMedium),
                                                    int(sizeof(kNoticeFontRobotoMedium)), 32.0f * scale, &cfg,
                                                    kRanges);
    g_fonts[i].regular = atlas->AddFontFromMemoryTTF(const_cast<unsigned char*>(kNoticeFontRobotoRegular),
                                                     int(sizeof(kNoticeFontRobotoRegular)), 21.0f * scale, &cfg,
                                                     kRanges);
    g_fonts[i].mono = atlas->AddFontFromMemoryTTF(const_cast<unsigned char*>(kNoticeFontCousineRegular),
                                                  int(sizeof(kNoticeFontCousineRegular)), 28.0f * scale, &cfg,
                                                  kRanges);
  }
}

void RegisterLegalNotice(rex::ui::ImGuiDrawer* drawer) {
  if (!drawer) return;
  if (!REXCVAR_GET(street12_legal_notice)) {
    g_phase.store(Phase::kDone, std::memory_order_release);
    return;
  }
  drawer->AddDialog(new LegalNoticeDialog(drawer));
}

void WaitForLegalNotice() {
  if (!REXCVAR_GET(street12_legal_notice)) return;
  const auto from = std::chrono::steady_clock::now();
  while (g_phase.load(std::memory_order_acquire) != Phase::kDone) {
    if (!g_drawn_once.load(std::memory_order_acquire) && Seconds(from) > kNeverShownSeconds) {
      REXLOG_WARN("[street12] CRT bootup screen never reached the screen in {:.0f} s: continuing",
                  kNeverShownSeconds);
      return;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(16));
  }
}

void ShutdownLegalNotice() {
  g_audio_stop.store(true, std::memory_order_release);
  if (g_audio_thread.joinable()) {
    g_audio_thread.join();
  }
  g_phase.store(Phase::kDone, std::memory_order_release);
}

}  // namespace street12

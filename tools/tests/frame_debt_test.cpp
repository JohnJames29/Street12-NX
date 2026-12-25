// street12-nx (2026-12-24): renut_engine/frame_debt.h, and what it does to a match's frames on a 60 Hz display that shows
// the images in order. Build: clang++ -std=c++20 -O2 -I app/src tools/tests/frame_debt_test.cpp -o frame_debt_test
#include "renut_engine/frame_debt.h"

#include <array>
#include <cstdio>
#include <random>

using banjo::display_sync::FrameDebt;
constexpr uint64_t kMs = 1'000'000, kP = 16'666'667;
static int failed = 0;
#define CHECK(x) do { if (!(x)) { ++failed; std::printf("FAILED %s:%d %s\n", __FILE__, __LINE__, #x); } } while (0)

struct Result { double fps, repeats; };
// Frames of mean ms of work (sd, now and then a spike); cap 0: each timed from the one before.
static Result Play(double mean, double sd, double spike, uint64_t cap) {
  std::mt19937_64 r(5);
  std::normal_distribution<double> work(mean, sd), pipe(22, 0.8);
  std::uniform_real_distribution<double> u(0, 1);
  FrameDebt debt;
  uint64_t previous = 0, ready = 0, refresh = 0, repeats = 0;
  constexpr int n = 36000;
  for (int i = 0; i < n; ++i) {
    const double w = std::max(6.0, work(r)) + (u(r) < spike ? 4 + 8 * u(r) : 0);
    const uint64_t now = previous + uint64_t(w * kMs), due = previous + kP;
    uint64_t at = now;
    if (now >= due) { if (cap) debt.Late(now - due, cap); }
    else at = debt.owed() ? debt.Release(now, due, kP) : due;
    CHECK(at >= now && at - previous >= kP / 2);
    CHECK(debt.owed() <= cap);
    previous = at;
    ready = std::max(ready, at + uint64_t(pipe(r) * kMs));
    refresh += kP;
    while (refresh < ready) { refresh += kP; ++repeats; }
  }
  const double seconds = double(previous) / 1e9;
  return {n / seconds, repeats / seconds * 10};
}

int main() {
  FrameDebt d;
  d.Late(4 * kMs, 16 * kMs);
  CHECK(d.owed() == 4 * kMs);
  CHECK(d.Release(1 * kMs, 3 * kMs, kP) == 1 * kMs && d.owed() == 2 * kMs);   // no sooner than now
  CHECK(d.Release(0, 10 * kMs, kP) == 8 * kMs && d.owed() == 0);              // the rest: back on time
  CHECK(d.Release(0, 10 * kMs, kP) == 10 * kMs);
  d.Late(900 * kMs, 16 * kMs);                                                // a load
  d.Late(900 * kMs, 16 * kMs);
  CHECK(d.owed() == 16 * kMs);
  CHECK(d.Release(0, kP, kP) == kP - kP / 2);                                 // half a refresh a frame at most
  for (auto [mean, sd, spike] : {std::array{15.3, 2.3, .03}, std::array{15.7, 2.5, .05}, std::array{16.4, 2.7, .05}}) {
    const Result a = Play(mean, sd, spike, 0), b = Play(mean, sd, spike, 16 * kMs);
    std::printf("%.1f ms of work: %.1f fps, %.1f repeated images in 10 s -> %.1f fps, %.1f\n", mean, a.fps, a.repeats, b.fps, b.repeats);
    CHECK(b.repeats < a.repeats * 0.6 && b.fps > a.fps);
  }
  std::printf(failed ? "%d FAILED\n" : "frame_debt_test: PASS\n", failed);
  return failed != 0;
}

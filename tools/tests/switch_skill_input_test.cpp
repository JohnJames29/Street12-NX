// Standalone verification test for Switch skill-move stick math & flick latching
// (rex/input/switch/switch_stick_math.h). Mirrors EA Sports FIFA Street's exact
// sub_83463478 quadratic deadzone/scaling formula (deadzone 8689, range 32767).
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

#include "rex/input/switch/switch_stick_math.h"

using rex::input::switchpad::ApplyRadialDeadzone;
using rex::input::switchpad::NormalizeStickOuterRing;
using rex::input::switchpad::RightStickFlickTracker;

static constexpr double kPi = 3.14159265358979323846;

// EA Sports FIFA Street sub_83463478 right-stick curve (from fifadllzf/renut_recomp.55.cpp):
//   deadzone = 8689.0f (0x4607C400), max = 32767.0f (0x46FFFE00), inv = 1 / (32767 - 8689)
//   out = (x, y) * (len - 8689) / (32767 - 8689) -> then * 1000 / 32767 -> [-1000, 1000]
static void EaRightStickScale(int32_t rx, int32_t ry, double& out_x, double& out_y, double& out_mag) {
  const double len = std::min(32767.0, std::sqrt(double(rx) * rx + double(ry) * ry));
  constexpr double kDead = 8689.0;
  constexpr double kMax = 32767.0;
  if (len < kDead) {
    out_x = 0.0;
    out_y = 0.0;
    out_mag = 0.0;
    return;
  }
  const double factor = (len - kDead) / (kMax - kDead);
  out_x = (double(rx) * factor) * 1000.0 / kMax;
  out_y = (double(ry) * factor) * 1000.0 / kMax;
  out_mag = std::sqrt(out_x * out_x + out_y * out_y);
}

static double AngleDiffDeg(double a_deg, double b_deg) {
  double d = std::fabs(a_deg - b_deg);
  while (d > 180.0) d = std::fabs(d - 360.0);
  return d;
}

int main() {
  int checks = 0;

  // 1. Cardinals (N/S/E/W) at 88% Switch rim reach full 32767 and EA 1000/1000 with 0.0 deg error.
  {
    const int rim = int(std::llround(32767.0 * 0.88));
    const int cardinals[4][2] = {{0, rim}, {0, -rim}, {rim, 0}, {-rim, 0}};
    for (auto& c : cardinals) {
      int32_t x = c[0], y = c[1];
      NormalizeStickOuterRing(x, y, 88);
      const double mag = std::sqrt(double(x) * x + double(y) * y);
      double ex, ey, em;
      EaRightStickScale(x, y, ex, ey, em);
      assert(std::fabs(mag - 32767.0) <= 1.5);
      assert(std::fabs(em - 1000.0) <= 1.0);
      ++checks;
    }
  }

  // 2. Diagonals (all 8 octants + 22.5/67.5 deg) preserve angle < 0.1 deg and boost EA output to ~1000.
  {
    const double rim = 32767.0 * 0.88;
    for (int i = 0; i < 16; ++i) {
      const double deg = i * 22.5;
      const double rad = deg * kPi / 180.0;
      int32_t x_raw = int32_t(std::llround(std::cos(rad) * rim));
      int32_t y_raw = int32_t(std::llround(std::sin(rad) * rim));
      double ex0, ey0, em0;
      EaRightStickScale(x_raw, y_raw, ex0, ey0, em0);
      int32_t x = x_raw, y = y_raw;
      NormalizeStickOuterRing(x, y, 88);
      double ex1, ey1, em1;
      EaRightStickScale(x, y, ex1, ey1, em1);
      const double out_deg = std::atan2(double(y), double(x)) * 180.0 / kPi;
      assert(AngleDiffDeg(deg, out_deg) < 0.1);
      assert(em1 >= 998.0);
      assert(em1 > em0 + 150.0);  // Raw 88% rim only hits ~836/1000 (even worse at 80%: ~570/1000!)
      ++checks;
    }
  }

  // 3. Outer ring 100% is an exact no-op.
  {
    int32_t x = 12345, y = -23456;
    NormalizeStickOuterRing(x, y, 100);
    assert(x == 12345 && y == -23456);
    ++checks;
  }

  // 4. Quick flick (center -> 65% peak -> back to 15%) between 30 Hz polls, WITH intervening non-read polls.
  {
    RightStickFlickTracker tr;
    int32_t cx = 0, cy = 0;
    tr.Apply(cx, cy, true);  // initial neutral read (last_read_near = true)

    // Intervening HID samples: peak right at 65% raw (~74% normalized) then drop back to 15%.
    int32_t sx = int32_t(32767 * 0.65), sy = 0;
    NormalizeStickOuterRing(sx, sy, 88);
    tr.ObserveSample(sx, sy);

    // Non-read polls (EnumerateDevices, SetDeviceVibration, GetKeystroke) must NOT wipe the flick!
    int32_t rx = 2000, ry = 0;
    NormalizeStickOuterRing(rx, ry, 88);
    assert(tr.Apply(rx, ry, /*consume=*/false));
    assert(rx == sx && ry == sy);
    rx = 2000; ry = 0;
    NormalizeStickOuterRing(rx, ry, 88);
    assert(tr.Apply(rx, ry, /*consume=*/false));
    assert(rx == sx && ry == sy);

    // Actual GetDeviceState read consumes and returns peak!
    rx = 2000; ry = 0;
    NormalizeStickOuterRing(rx, ry, 88);
    assert(tr.Apply(rx, ry, /*consume=*/true));
    assert(rx == sx && ry == sy);

    // Subsequent neutral GetDeviceState read does NOT repeat the old flick!
    rx = 0; ry = 0;
    assert(!tr.Apply(rx, ry, /*consume=*/true));
    assert(rx == 0 && ry == 0);
    ++checks;
  }

  // 5. Mid-return flick (center -> 75% peak -> currently at 40% mid-return).
  {
    RightStickFlickTracker tr;
    int32_t cx = 0, cy = 0;
    tr.Apply(cx, cy, true);

    int32_t px = 0, py = int32_t(32767 * 0.75);
    NormalizeStickOuterRing(px, py, 88);
    tr.ObserveSample(px, py);

    int32_t cur_x = 0, cur_y = int32_t(32767 * 0.40);
    NormalizeStickOuterRing(cur_x, cur_y, 88);
    assert(tr.Apply(cur_x, cur_y, /*consume=*/true));
    assert(cur_x == px && cur_y == py);
    ++checks;
  }

  // 6. Continuous circular sweep (roulette / ball roll / elastico / stepover) NEVER gets overridden by stale peak!
  {
    RightStickFlickTracker tr;
    int32_t cx = 0, cy = 0;
    tr.Apply(cx, cy, true);  // starts neutral

    const double rim = 32767.0 * 0.88;
    // Frame 1: push right and hold
    int32_t x1 = int32_t(rim), y1 = 0;
    NormalizeStickOuterRing(x1, y1, 88);
    tr.ObserveSample(x1, y1);
    assert(!tr.Apply(x1, y1, true));  // held, not returning

    // Frames 2..9: sweep 360 degrees continuously
    for (int step = 1; step <= 8; ++step) {
      const double rad = (step * 45.0) * kPi / 180.0;
      int32_t sx = int32_t(std::llround(std::cos(rad) * rim));
      int32_t sy = int32_t(std::llround(std::sin(rad) * rim));
      NormalizeStickOuterRing(sx, sy, 88);
      int32_t ex = sx, ey = sy;
      tr.ObserveSample(sx, sy);
      assert(!tr.Apply(sx, sy, true));  // MUST pass live vector unchanged!
      assert(sx == ex && sy == ey);
    }
    ++checks;
  }

  // 7. Diagonal flick preserves exact diagonal angle.
  {
    RightStickFlickTracker tr;
    int32_t cx = 0, cy = 0;
    tr.Apply(cx, cy, true);
    int32_t px = int32_t(32767 * 0.50), py = int32_t(32767 * 0.50);  // ~70.7% diagonal
    NormalizeStickOuterRing(px, py, 88);
    tr.ObserveSample(px, py);
    int32_t rx = 0, ry = 0;
    assert(tr.Apply(rx, ry, true));
    const double ang = std::atan2(double(ry), double(rx)) * 180.0 / kPi;
    assert(AngleDiffDeg(ang, 45.0) < 0.1);
    ++checks;
  }

  // 8. Radial deadzone check.
  {
    int32_t x = 1500, y = 0;
    ApplyRadialDeadzone(x, y, 10);
    assert(x == 0 && y == 0);
    x = 32767; y = 0;
    ApplyRadialDeadzone(x, y, 10);
    assert(x == 32767 && y == 0);
    ++checks;
  }

  std::printf("switch_skill_input_test: PASS (%d check groups)\n", checks);
  return 0;
}

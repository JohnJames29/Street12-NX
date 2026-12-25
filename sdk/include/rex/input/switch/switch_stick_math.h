/**
 * @file        rex/input/switch/switch_stick_math.h
 * @brief       Pure analog-stick outer-ring normalization, radial deadzone, and right-stick flick latching
 *              for Nintendo Switch controllers (standalone testable without libnx).
 */

#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace rex::input::switchpad {

inline constexpr int32_t kStickMax = 32767;
inline constexpr int32_t kFlickFar = 18022;   // 55% of full tilt (catches crisp short skill flicks)
inline constexpr int32_t kFlickNear = 9830;   // 30% of full tilt (neutral/return threshold)
inline constexpr int64_t kFlickFar2 = int64_t(kFlickFar) * kFlickFar;
inline constexpr int64_t kFlickNear2 = int64_t(kFlickNear) * kFlickNear;

inline int64_t StickRadiusSq(int32_t x, int32_t y) {
  return int64_t(x) * int64_t(x) + int64_t(y) * int64_t(y);
}

inline int32_t ClampStickInt(int64_t v) {
  return static_cast<int32_t>(std::clamp<int64_t>(v, -kStickMax, kStickMax));
}

// Purely radial outer-ring normalization: compensates for Switch Joy-Con / Pro Controller circular rims
// (~85-90% of 32767) without altering stick angle (atan2(y, x)), axial response, or center behavior.
// outer_ring_pct >= 100 or <= 0 is a no-op.
inline void NormalizeStickOuterRing(int32_t& x, int32_t& y, int32_t outer_ring_pct) {
  if (outer_ring_pct >= 100 || outer_ring_pct <= 0 || (x == 0 && y == 0)) {
    return;
  }
  const double dx = double(x);
  const double dy = double(y);
  const double r = std::sqrt(dx * dx + dy * dy);
  if (r <= 0.0) {
    return;
  }
  const double scale = 100.0 / double(outer_ring_pct);
  const double r_out = std::min(double(kStickMax), r * scale);
  const double factor = r_out / r;
  x = ClampStickInt(std::llround(dx * factor));
  y = ClampStickInt(std::llround(dy * factor));
}

// Radial deadzone rescaled smoothly so full tilt stays at 32767.
inline void ApplyRadialDeadzone(int32_t& x, int32_t& y, int32_t deadzone_pct) {
  if (deadzone_pct <= 0) {
    return;
  }
  const float len = std::sqrt(float(x) * float(x) + float(y) * float(y));
  const float inner = float(kStickMax) * float(deadzone_pct) / 100.0f;
  if (len <= inner) {
    x = 0;
    y = 0;
    return;
  }
  const float out = std::min(float(kStickMax), (len - inner) * float(kStickMax) / (float(kStickMax) - inner));
  x = ClampStickInt(static_cast<int64_t>(float(x) * out / len));
  y = ClampStickInt(static_cast<int64_t>(float(y) * out / len));
}

// Tracks peak right-stick flicks across HID ring samples between actual game GetDeviceState reads.
// Non-read polls (EnumerateDevices, SetDeviceVibration, GetKeystroke) MUST call ObserveSample only and
// NEVER consume/wipe pending flick state or advance last_read_near.
struct RightStickFlickTracker {
  bool last_read_near = true;
  bool has_pending_flick = false;
  int32_t pending_x = 0;
  int32_t pending_y = 0;
  int64_t pending_r2 = 0;

  void Reset() {
    last_read_near = true;
    has_pending_flick = false;
    pending_x = 0;
    pending_y = 0;
    pending_r2 = 0;
  }

  // Called for each new HID sample (already outer-ring normalized if configured).
  void ObserveSample(int32_t sx, int32_t sy) {
    if (!last_read_near) {
      return;  // Continuous hold / circular sweep: never latch a stale peak
    }
    const int64_t r2 = StickRadiusSq(sx, sy);
    if (r2 >= kFlickFar2 && r2 > pending_r2) {
      pending_x = sx;
      pending_y = sy;
      pending_r2 = r2;
      has_pending_flick = true;
    }
  }

  // Read-only preview (for non-read polls) or consuming read (for GetDeviceState).
  // cur_x/cur_y are the normalized current stick position.
  bool Apply(int32_t& cur_x, int32_t& cur_y, bool consume) {
    const int32_t raw_x = cur_x;
    const int32_t raw_y = cur_y;
    const int64_t cur_r2 = StickRadiusSq(raw_x, raw_y);
    bool latched = false;

    if (last_read_near && has_pending_flick) {
      // Substitute peak if stick returned near center (<= 30%) OR is mid-return (peak >= 1.2x current).
      const bool returning = (cur_r2 <= kFlickNear2) || (pending_r2 * 100 >= cur_r2 * 144);
      if (returning) {
        cur_x = pending_x;
        cur_y = pending_y;
        latched = true;
      }
    }

    if (consume) {
      has_pending_flick = false;
      pending_r2 = 0;
      last_read_near = (cur_r2 <= kFlickNear2);
    }
    return latched;
  }
};

}  // namespace rex::input::switchpad

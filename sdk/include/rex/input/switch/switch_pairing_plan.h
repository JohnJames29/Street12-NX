/**
 * @file        rex/input/switch/switch_pairing_plan.h
 * @brief       Pure mode-detection and Switch controller applet planning helpers
 *
 * @license     BSD 3-Clause License
 *              See LICENSE file in the project root for full license text.
 */

#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace rex::input::nx {

enum class ConsoleMode : uint8_t {
  kHandheld = 0,
  kTabletop = 1,
  kDocked = 2,
};

struct PairingPlan {
  int min_players = 1;
  int max_players = 4;
  bool single_mode = false;
};

constexpr const char* ConsoleModeName(ConsoleMode mode) {
  switch (mode) {
    case ConsoleMode::kHandheld:
      return "handheld";
    case ConsoleMode::kTabletop:
      return "tabletop";
    case ConsoleMode::kDocked:
      return "docked";
  }
  return "unknown";
}

// Distinguishes docked, handheld (undocked with attached Joy-Cons), and tabletop
// (undocked without attached handheld rails), matching WOTW-NX's mode rules.
constexpr ConsoleMode DetectConsoleMode(bool docked, bool handheld_connected, bool handheld_style) {
  if (docked) {
    return ConsoleMode::kDocked;
  }
  if (handheld_connected && handheld_style) {
    return ConsoleMode::kHandheld;
  }
  return ConsoleMode::kTabletop;
}

// Plans hidLaShowControllerSupportForSystem parameters per console mode,
// mirroring WOTW-NX's PlanControllerSupport.
// HOS enable_single_mode admits HidNpadIdType_Handheld when solo or unknown
// (human_count <= 1), but overrides count limits; multiplayer setup clears
// single_mode and uses min=0, max=remaining wireless slots to preserve P1.
constexpr PairingPlan PlanControllerSupport(ConsoleMode mode, int playable_slots,
                                            int human_count) {
  const int cap = std::clamp(playable_slots, 1, 4);
  if (mode == ConsoleMode::kHandheld && human_count <= 1) {
    return PairingPlan{1, 1, true};
  }
  if (mode == ConsoleMode::kHandheld) {
    return PairingPlan{0, std::clamp(cap - 1, 1, 3), false};
  }
  return PairingPlan{1, cap, false};
}

// Maps physical driver slot indices (0=handheld, 1..4=wireless Npad No1..No4)
// to Switch guest player numbers, returning UINT32_MAX for slots excluded in
// the active console mode so handheld and wireless indices never collide.
constexpr uint32_t AssignPlayerNumber(ConsoleMode mode, size_t slot_index) {
  if (mode == ConsoleMode::kHandheld) {
    if (slot_index == 0) {
      return 0u;
    }
    if (slot_index <= 3) {
      return static_cast<uint32_t>(slot_index);
    }
    return UINT32_MAX;
  }
  if (slot_index >= 1 && slot_index <= 4) {
    return static_cast<uint32_t>(slot_index - 1);
  }
  return UINT32_MAX;
}

}  // namespace rex::input::nx

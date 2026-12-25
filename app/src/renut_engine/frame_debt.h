// street12-nx (2026-12-24, the user's Switch OLED, build 768127a7: "the game is still a bit stuttery"): the time late
// frames took over theirs, made up for by the frames after them that end early (display_sync.cpp, NextRelease).
//
// The limiter timed each frame from the release before it, so a frame 4 ms late moved every later one 4 ms back: at
// 57 fps in the match's arenas it still waited 97 ms a second. The display shows the images in order, one a refresh, so
// frames that catch up are all shown, evenly, and each refresh the game does not fall behind is an image not repeated.
#pragma once

#include <algorithm>
#include <cstdint>

namespace banjo::display_sync {

class FrameDebt {
 public:
  // A frame that ended late ns after its time. Never more than cap: a load is not made up for.
  void Late(uint64_t late, uint64_t cap) { owed_ = std::min(owed_ + std::min(late, cap), cap); }
  // The release of a frame that ended at now, before its time (due): sooner by what is owed, at most half a refresh.
  uint64_t Release(uint64_t now, uint64_t due, uint64_t period) {
    const uint64_t back = std::min({owed_, due - now, period / 2});
    owed_ -= back;
    return due - back;
  }
  uint64_t owed() const { return owed_; }

 private:
  uint64_t owed_ = 0;
};

}  // namespace banjo::display_sync

// street12-nx (2026-11-28): a PC build without Renut's renderer (BANJO_RENUT_RENDERER OFF, the base's tools\build_pc.bat
// default) did not link: src/katamari_keys.cpp (the frame cap), src/profiler/profiler.cpp and profiler_overlay.h call
// the display-sync and frame-statistics functions that live in Renut's library (cmake/banjo_renut_gpu.cmake). Built only
// in that case, these answer as Renut's do with no display and no renderer: no refresh to follow, no frames counted.
// FIFA Street's first PC runs draw with the SDK's emulated GPU (banjo_renderer = "emulated").
#include <cstdint>

#include "renut_engine/display_sync.h"
#include "renut_engine/perf/frame_stats.h"

namespace banjo::display_sync {
void Start() {}
uint64_t NextRelease(uint64_t, uint64_t, uint64_t, bool* anchored) {
  if (anchored) *anchored = false;
  return 0;  // the display's refresh is not known: the limiter keeps its own timer
}
void NoteRelease(uint64_t, bool) {}
bool QueueDrainOn() { return false; }
bool FramePacingOn() { return false; }
void WaitForFrameStart() {}
bool TakeHold() { return false; }
}  // namespace banjo::display_sync

namespace renut::frame_stats {
void OnGameThreadWait(double, int) {}
PacingSnapshot GetPacingSnapshot() { return {}; }
}  // namespace renut::frame_stats

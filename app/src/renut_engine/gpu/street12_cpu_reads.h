// street12-nx (2026-11-29, the crowd's brightness and the Gym's court lighting): which textures the game resolves into
// (D3DDevice_Resolve, the game thread) and which textures its CPU then locks to read (LockResource with D3DLOCK_READONLY).
// Renut keeps resolves on the GPU (only a 1x1 32-bit float one is copied back: sasrt_renut_resolve_readback), so a CPU
// read of any other resolve destination reads whatever guest memory held. Every read-only texture lock is logged (the
// first 300, at most 3 a texture) with whether that texture was a resolve destination, its resolves and the last one's
// age. Cheap: one table insert a resolve (a few a frame), one lookup a read lock (rare).
#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>

namespace street12::cpu_reads {

struct ResolveEntry {
  std::atomic<uint32_t> texture{0};
  std::atomic<uint32_t> resolves{0};
  std::atomic<uint64_t> last_us{0};
  std::atomic<uint32_t> locks_logged{0};
  std::atomic<uint32_t> written_resolves{0};  // the executed count its last write-back covered
  // street12-nx (2026-12-05, Codex's third review): resolves the render thread has run (NoteResolveExecuted). 'resolves'
  // counts them when the game asks (a recorded command buffer's when recorded), before the renderer has them: a CPU
  // read between the two copied the old image and marked the new resolve written, so its bytes never reached guest
  // memory (the crowd's spectators lit by a stale probe record). The write-back now compares this count, on the render
  // thread, after every job queued before the lock.
  std::atomic<uint32_t> executed_resolves{0};
};
constexpr uint32_t kSlots = 4096;
inline ResolveEntry g_entries[kSlots];

inline uint64_t NowUs() {
  return uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(
                      std::chrono::steady_clock::now().time_since_epoch())
                      .count());
}

inline ResolveEntry *Find(uint32_t texture, bool insert) {
  if (!texture)
    return nullptr;
  uint32_t h = (texture >> 4) * 0x9E3779B1u;
  for (uint32_t i = 0; i < 64; ++i) {
    ResolveEntry &e = g_entries[(h + i) & (kSlots - 1)];
    uint32_t t = e.texture.load(std::memory_order_acquire);
    if (t == texture)
      return &e;
    if (t == 0) {
      if (!insert)
        return nullptr;
      uint32_t expected = 0;
      if (e.texture.compare_exchange_strong(expected, texture) || expected == texture)
        return &e;
    }
  }
  return nullptr;
}

// The render thread, as it runs a resolve into 'texture'.
inline void NoteResolveExecuted(uint32_t texture) {
  if (ResolveEntry *e = Find(texture, true))
    e->executed_resolves.fetch_add(1, std::memory_order_release);
}

inline void NoteResolve(uint32_t texture) {
  if (ResolveEntry *e = Find(texture, true)) {
    e->resolves.fetch_add(1, std::memory_order_relaxed);
    e->last_us.store(NowUs(), std::memory_order_relaxed);
  }
}

}  // namespace street12::cpu_reads

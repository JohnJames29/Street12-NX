// street12-nx (2026-12-24, the user's Switch OLED, build 768127a7: "occasional audio stutters"): how many mixed blocks FIFA
// Street has ready for its audio output (rex/audio/audio_system.h, SetGuestBlocksReady; SwitchAudioSystem::GatedTick).
//
// EA's audio core has a "Dac" thread (sub_832982E0). It has the mix of the next 256 samples made, copies it into a ring of
// three blocks (slot state 0 -> 1), hands the filled slots to its XAudio2 source voice (sub_83276160: 1 -> 2) and waits on a
// semaphore that the voice's end-of-buffer callback releases (2 -> 0). So the slots in state 2 are what XAudio2 can still
// play; without one it plays silence.
//   *0x83E333B8 -> system, +64 -> Dac: +220 slots in the ring, +232 -> their states (a word each)
//   0x83E333BC running (a byte), 0x83E333D8 its state (1: playing)
#include "street12_audio_ring.h"

#include <rex/audio/audio_system.h>
#include <rex/logging.h>
#include <rex/system/function_dispatcher.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xmemory.h>

#include <atomic>
#include <cstdint>
#include <cstring>

namespace street12 {
namespace {

constexpr uint32_t kDacThread = 0x832982E0, kSystem = 0x83E333B8, kRunning = 0x83E333BC, kState = 0x83E333D8;

uint32_t Word(const rex::memory::Memory* memory, uint32_t address) {
  uint32_t v;
  std::memcpy(&v, memory->TranslateVirtual<const uint8_t*>(address), 4);
  return __builtin_bswap32(v);
}
// A pointer into the heaps the game's audio lives in: aligned, and not a small number or the image's own end.
bool Pointer(uint32_t p) { return p >= 0x10000u && p < 0xFFFF0000u && (p & 3u) == 0u; }

int BlocksReady() {
  const auto* const memory = rex::system::kernel_state()->memory();
  if (*memory->TranslateVirtual<const uint8_t*>(kRunning) == 0 || Word(memory, kState) != 1u) return -1;
  const uint32_t system = Word(memory, kSystem);
  if (!Pointer(system)) return -1;
  const uint32_t dac = Word(memory, system + 64u);
  if (!Pointer(dac)) return -1;
  const uint32_t slots = Word(memory, dac + 220u), states = Word(memory, dac + 232u);
  if (slots == 0u || slots > 16u || !Pointer(states)) return -1;
  int ready = 0;
  for (uint32_t i = 0; i < slots; ++i) {
    const uint32_t state = Word(memory, states + 4u * i);
    if (state > 2u) return -1;
    ready += state == 2u;
  }
  static std::atomic<bool> told{false};
  if (!told.exchange(true, std::memory_order_relaxed))
    REXLOG_INFO("[audio] the game's mixer ring: {} blocks, {} ready (audio_switch_wait_for_mixer)", slots, ready);
  return ready;
}

}  // namespace

void InstallAudioRing() {
  if (rex::system::kernel_state()->function_dispatcher()->GetFunction(kDacThread)) rex::audio::SetGuestBlocksReady(&BlocksReady);
}

}  // namespace street12

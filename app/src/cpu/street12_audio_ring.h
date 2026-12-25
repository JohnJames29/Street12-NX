// street12-nx (2026-12-24): how many mixed blocks the game has ready for its audio output (street12_audio_ring.cpp).
#pragma once

namespace street12 {
// Once fifadllzf.xex.dll is loaded (the guest D3D device's creation): the audio output asks before it asks for a frame.
void InstallAudioRing();
}  // namespace street12

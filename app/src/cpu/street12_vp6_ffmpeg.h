// street12-nx (2026-12-24): FIFA Street's movies decoded by FFmpeg (street12_vp6_ffmpeg.cpp).
#pragma once

namespace street12 {
// Once fifadllzf.xex.dll's functions are registered (the guest D3D device's creation): its movie decoder's row job
// goes to FFmpeg's VP6 decoder.
void InstallVp6Decoder();
}  // namespace street12

// street12-nx (2026-12-05): FIFA Street's text with the Switch's names (street12_locale.cpp).
#pragma once

#include <filesystem>

namespace street12 {
// Before the VFS is mounted: the patched copy of the game's data/loc/locale.big in cache_root (made when missing or out
// of date), registered as the file the game reads.
void PrepareLocale(const std::filesystem::path& game_root, const std::filesystem::path& cache_root);
}  // namespace street12

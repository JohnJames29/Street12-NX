// street12-nx (2026-11-28): FIFA Street (2012)'s own layer in the base's app (docs/street12-ultimate-notes.md), grafted
// from the original Street12-NX project (src/street_app.h): the player's install layout and World Tour's DLC module.
// Called from src/renut_app.h's overrides; the base's own work there is unchanged.
#pragma once

#include <array>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/filesystem/vfs.h>
#include <rex/logging.h>
#include <rex/rex_app.h>
#include <rex/runtime.h>

namespace street12 {

// src/street12_reports.cpp: the self-check and census reports when the emulated GPU draws (the PC).
void StartEmulatedReports();
void StopEmulatedReports();

// The player's settings file beside the NRO / exe, as the last release named it.
inline constexpr std::string_view kConfigFileName = "street12-nx.toml";
// The profiles' folder beside the NRO, the last release's (its app name): renut_app.h OnFinalizePaths (Switch).
inline constexpr std::string_view kUserFolderName = "street12-nx";

// The game files beside the NRO / exe: GameData/ (the last release's folder), then the base's game_root/.
inline void ConfigureGameDataRoot(rex::PathConfig& paths) {
  if (!paths.game_data_root.empty()) return;
  const auto folder = rex::filesystem::GetExecutableFolder();
  if (folder.empty()) return;
  std::error_code ec;
  for (const char* name : {"GameData", "game_root"}) {
    const auto candidate = folder / name;
    if (std::filesystem::is_directory(candidate, ec)) {
      paths.game_data_root = candidate;
      return;
    }
  }
}

// World Tour asks for its competition engine by a root-level name, game:\FootballCompEngzf.xex.dll; the disc keeps it in
// its DLC folder. The original project's alias (src/street_app.h OnLoadXexImage), both game: and d: reaching it.
inline void RegisterDlcModuleAlias(rex::Runtime* runtime) {
  if (!runtime) return;
  auto* vfs = runtime->file_system();
  if (!vfs) return;
  std::string disc_root;
  if (!vfs->FindSymbolicLink("game:", disc_root)) return;
  disc_root += '\\';
  vfs->RegisterSymbolicLink(disc_root + "FootballCompEngzf.xex.dll",
                            disc_root + "dlc\\dlc_FootballCompEng\\dlc\\FootballCompEng\\FootballCompEngzf.xex.dll");
}

// FIFA's own defaults the toml can override. The PC's emulated GPU (gpu_plugin = "xenos"): FIFA fetches textures whose
// fetch constants carry an invalid tag but valid addresses and formats (the FIFA Street Android port's evidence; the
// original Street12-NX set this on the desktop). Renut works at the Direct3D level and never reads the key.
inline void ApplyGameDefaults() {
  constexpr std::string_view invalid_fetch = "gpu_allow_invalid_fetch_constants";
  if (rex::cvar::GetFlagSource(invalid_fetch) == rex::cvar::Source::kDefault) {
    rex::cvar::SetFlagByName(invalid_fetch, "true");
  }
  // Renut's record heap (src/renut_engine/gpu/guest/guest_records.cpp): 8 MiB, not the base's 64. FIFA's own pools take
  // the guest physical memory its Direct3D left; with 64 MiB reserved, a match's textures found none (FIFA's records
  // peak at 0.5 MiB).
  constexpr std::string_view record_heap = "street12_renut_record_heap_mb";
  if (rex::cvar::GetFlagSource(record_heap) == rex::cvar::Source::kDefault) {
    rex::cvar::SetFlagByName(record_heap, "8");
  }
}

// The NRO's build ID in the log, so a console log names its executable even when the session never crashes.
inline void LogNroBuildId() {
#if REX_PLATFORM_SWITCH
  std::ifstream nro(rex::filesystem::GetExecutablePath(), std::ios::binary);
  std::array<char, 0x60> header{};
  if (!nro.read(header.data(), header.size()) || std::memcmp(header.data() + 0x10, "NRO0", 4) != 0) return;
  std::string build_id;
  build_id.reserve(64);
  constexpr std::string_view digits = "0123456789ABCDEF";
  for (size_t i = 0x40; i < header.size(); ++i) {
    const auto byte = static_cast<unsigned char>(header[i]);
    build_id += digits[byte >> 4];
    build_id += digits[byte & 0xF];
  }
  REXLOG_INFO("STREET12-NX NRO build ID {}", build_id);
#endif
}

}  // namespace street12

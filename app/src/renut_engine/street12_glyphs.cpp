// street12-nx (2026-11-30, the user's Switch polish): button prompts that match the buttons, and the controls by context.
//
// The user's rule for the release: menus by Nintendo's convention (A confirms, B goes back), play by FIFA Street's own
// layout (the buttons by position: the bottom button, Switch B, passes as the Xbox 360's A did). FIFA draws its prompts
// with one 32x32 glyph per Xbox button (a white letter in a black circle, the same look as the Switch's own prompts),
// shared by menus and play. So one flag decides both: while the match is live (a texture only the live match's HUD
// binds, street12_play_markers, was bound in the last few frames) the controls go by position and the A/B/X/Y glyphs
// show the Switch button that now presses each (Xbox A's glyph reads B, and so on); else the controls go by letter and
// the glyphs keep their letters. A prompt then always names the button that works at that moment.
//
// The glyph variants are DDS files of the texture's own format in the texture pack (textures/replace next to the NRO):
// <hash>.play.dds for play (and <hash>.menu.dds for menus, else the texture as the game has it). The texture tools
// (texture_tools.cpp, replace_textures) hash each texture once; this keeps the few it needs by guest pointer, and at
// each bind of one writes the fetch constant of the moment's variant into its header before the bind reads it.
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/logging.h>
#include <rex/runtime.h>
#include <rex/system/xmemory.h>

REXCVAR_DEFINE_BOOL(street12_context_controls, true, "Street12/Input",
                    "Menus by Nintendo's convention (A confirms, B goes back), the live match by FIFA Street's layout "
                    "(buttons by position), with the button prompts following (needs replace_textures and the "
                    "texture pack). false: input_xbox_layout everywhere")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_STRING(street12_play_markers,
                      "cac4560ad398d40e,5e5236e4d05819b5,fc5202a6ab7a5b48,c14dad253414145a",
                      "Street12/Input",
                      "Content hashes (texture dump names, comma-separated) of textures only the live match's HUD "
                      "binds: while one was bound in the last few frames the match is live")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
// street12-nx (2026-12-05): the controller diagrams of the loading screens' controls cards and of the pause menu's
// Controls page (512x256 DXT5, the same picture in two encodings): the lists beside it name match actions, so while it is on screen the glyphs show the match's
// buttons; input stays as the menus have it (A confirms, B goes back).
REXCVAR_DEFINE_STRING(street12_glyph_markers, "c5c5aa5b2918104c,91c12ac7ab9c27f8", "Street12/Input",
                      "Content hashes (comma-separated) of textures that, while bound, make the A/B/X/Y glyphs show "
                      "the live match's buttons without changing the menus' input")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
// The A/B/X/Y glyphs (texture dump names, measured 2026-11-30 on the PC: 32x32 DXT5, a white letter in a black circle):
// in the live match each shows its partner (Xbox A, passing, is the Switch's bottom button, B: so A's glyph reads B).
REXCVAR_DEFINE_STRING(street12_glyph_pairs, "efafdcf7856f7f8b:e4b7693047554d59,78d0987b14c18a8d:4141a410a04bf8f9",
                      "Street12/Input",
                      "Glyph textures swapped in the live match, as HASH:HASH pairs (comma-separated): each shows the "
                      "game's own other glyph. Default: A with B, X with Y")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
// street12-nx (2026-12-05, the user: "reversed A/B menu prompts on the Controls screen"): a controls page's footer (B back,
// A select) binds its glyphs after the list's, last in the frame; a list without an A or a B (a tab of other buttons, the
// first frames of a tab) left the footer's glyph the frame's first bind, shown as the match's button.
REXCVAR_DEFINE_STRING(street12_footer_glyphs, "efafdcf7856f7f8b,e4b7693047554d59", "Street12/Input",
                      "Glyph textures (comma-separated) a controls page's footer uses (A select, B back): with a "
                      "controls diagram on screen, the last bind of each in a frame (as many binds as the frame before) "
                      "keeps the menus' letter, the others show the match's button")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
// street12-nx (2026-12-05, the user: "Correct the Manual Lob Pass callout independently rather than resizing the entire
// controller"): the In-Game Manual's controls pages show the loading cards' diagram (the same texture) with more callouts;
// its own variant (<hash>.manual.dds in the pack: a leader from the Manual Lob Pass marker to Y) is drawn while the
// manual's footer (B BACK, ZR TOGGLE PAGES) was drawn in the last two frames.
REXCVAR_DEFINE_STRING(street12_manual_variants, "c5c5aa5b2918104c", "Street12/Input",
                      "Content hashes (comma-separated) of textures drawn as <hash>.manual.dds while the In-Game "
                      "Manual's footer is on screen")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_STRING(street12_manual_footer, "e4b7693047554d59;a7e028bcbe995742,e0e8f712575f0913", "Street12/Input",
                      "The In-Game Manual's footer: groups (';') of content hashes (','), one of each group bound in the "
                      "last two frames (default: the B glyph; the ZR glyph's two encodings)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_STRING(street12_advanced_marker, "add92b73bf683862", "Street12/Input",
                      "Content hash of the Tactics callout line texture (256x32) on Advanced Offence and "
                      "Advanced Defence loading cards: while bound in the last two frames (outside the In-Game "
                      "Manual), street12_manual_variants textures draw as <hash>.advanced.dds")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
// street12-nx (2026-12-05, the user: "The native controller pairing pop-up should appear when entering the Select Sides
// screen, before players choose their teams. Allow up to four players to pair their controllers, then return to Select
// Sides with the correct player assignments. Do not trigger it during gameplay or unnecessarily interrupt menus"): the
// Select Sides screen's controller icon (its replaced texture) drawn again after at least 2 s without it, outside a live
// match, opens the system's controller applet once (the Switch input driver: up to four players, numbered without
// gaps; players No1-No4 are the game's players 1-4). Empty: never.
REXCVAR_DEFINE_STRING(street12_pairing_marker, "475c92245ee8ea73", "Street12/Input",
                      "Content hash of the Select Sides screen's controller icon: its first draw after 2 s without it "
                      "(outside a match) opens the system's controller pairing applet. Empty: never")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(street12_texture_census, false, "Street12/Debug",
                    "Diagnostic (with dump_textures or replace_textures): every 10 s, the small textures (256x256 or "
                    "less) bound in that time by content hash with their binds")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

bool RenutTextureUploadVariant(const std::filesystem::path& path, const uint32_t original[6], uint32_t out[6]);
bool RenutTextureAllowVariant(uint32_t texture, const uint32_t words[6]);
extern "C" void rex_input_set_layout_override(int layout);  // the Switch input driver (absent elsewhere: weak)
extern "C" void rex_input_show_controller_applet();          // the Switch input driver (absent elsewhere: weak)
extern std::atomic<uint64_t> g_banjo_game_frames;           // katamari_keys.cpp: the game's Swaps

#if defined(_WIN32)
extern "C" void rex_input_set_layout_override(int) {}  // the PC: no Switch input driver (the keyboard and pads map by letter)
extern "C" void rex_input_show_controller_applet() {}
#else
extern "C" __attribute__((weak)) void rex_input_set_layout_override(int) {}
extern "C" __attribute__((weak)) void rex_input_show_controller_applet() {}
#endif

namespace {

constexpr uint32_t kFetchConstantOffset = 0x1C;
constexpr uint64_t kLiveFrames = 45;  // a marker bound within this many game frames: live (0.75 s at 60 fps)

struct Glyph {
  uint32_t texture = 0;
  uint64_t hash = 0;
  uint32_t original[6] = {};  // the header's own fetch words (guest big-endian)
  uint32_t words[2][6] = {};  // [0] menus, [1] play
  int shown = -1;
  uint64_t frame = 0;  // the game frame of its last bind
  int binds = 0;       // its binds in that frame so far
  int last_binds = 0;  // its binds in the frame before (a footer glyph: the last of them is the footer's)
  bool footer = false; // street12_footer_glyphs
};

// Read lock-free at each bind: filled once per texture under g_mutex, published by the counts.
// Rings: the game makes the HUD's textures again at each resume (new pointers, console 2026-12-05) and may make its UI
// glyphs again; the oldest entries give way. An entry is used only while its header still holds its own words (a
// pointer freed and made into another texture is never written to: the entry is dropped at its next bind).
constexpr int kMaxGlyphs = 128, kMaxMarkers = 256;
Glyph g_glyphs[kMaxGlyphs];
std::atomic<int> g_glyph_count{0};
int g_glyph_next = 0;
struct Marker {
  uint32_t texture = 0;
  uint32_t word1 = 0;  // its fetch constant's second word (the base address) when registered
  int kind = 0;        // 0: the live match (input and glyphs), 1: glyphs only (street12_glyph_markers), 2+: the
                       // manual's footer groups (street12_manual_footer)
};
Marker g_markers[kMaxMarkers];
std::atomic<int> g_marker_count{0};
int g_marker_next = 0;
constexpr int kMaxKinds = 7;
constexpr int kAdvancedKind = kMaxKinds - 2;   // street12_advanced_marker
constexpr int kPairingKind = kMaxKinds - 1;    // street12_pairing_marker
constexpr uint64_t kPairingGapFrames = 60;     // 2 s at 30 fps without the icon: the screen entered again
std::atomic<uint64_t> g_marker_frame[kMaxKinds] = {};
int g_footer_groups = 0;

// street12_manual_variants: a texture whose header shows its replacement ([0]), manual ([1]), or advanced ([2]) variant.
struct ManualVariant {
  uint32_t texture = 0;
  uint32_t words[3][6] = {};
  bool has[3] = {true, false, false};
  int shown = 0;
};
constexpr int kMaxManual = 8;
ManualVariant g_manual[kMaxManual];

constexpr uint32_t kBloomBits = 4096;
std::atomic<uint64_t> g_watched_va_bits[kBloomBits / 64] = {};

inline uint32_t WatchedBloomIdx(uint32_t texture) {
  return ((texture >> 4) ^ (texture >> 16)) & (kBloomBits - 1u);
}

inline void NoteWatchedVa(uint32_t texture) {
  if (!texture)
    return;
  const uint32_t idx = WatchedBloomIdx(texture);
  g_watched_va_bits[idx >> 6].fetch_or(uint64_t(1) << (idx & 63), std::memory_order_release);
}

inline bool MaybeWatchedVa(uint32_t texture) {
  const uint32_t idx = WatchedBloomIdx(texture);
  return (g_watched_va_bits[idx >> 6].load(std::memory_order_relaxed) & (uint64_t(1) << (idx & 63))) != 0;
}
std::atomic<int> g_manual_count{0};
std::unordered_map<uint32_t, uint64_t> g_manual_pending;  // texture -> hash, between its hash and its patch
std::unordered_map<uint64_t, std::array<std::filesystem::path, 2>> g_manual_files;  // hash -> [manual, advanced]
std::mutex g_mutex;

std::vector<std::pair<uint64_t, int>> g_marker_hashes;  // hash, kind
std::unordered_map<uint64_t, uint64_t> g_pairs;  // glyph hash -> its partner's (both ways)
std::vector<uint64_t> g_footer_hashes;           // street12_footer_glyphs
std::unordered_map<uint64_t, std::array<std::filesystem::path, 2>> g_variant_files;  // hash -> [menu, play]
bool g_loaded = false;

// Census (street12_texture_census).
std::unordered_map<uint32_t, uint64_t> g_census_names;  // texture -> hash
std::unordered_map<uint64_t, uint32_t> g_census_counts;
std::chrono::steady_clock::time_point g_census_start{};

void LoadOnce() {
  if (g_loaded)
    return;
  g_loaded = true;
  for (int kind = 0; kind < 2; ++kind) {
    const std::string markers =
        kind ? REXCVAR_GET(street12_glyph_markers) : REXCVAR_GET(street12_play_markers);
    for (size_t at = 0; at < markers.size();) {
      size_t end = markers.find(',', at);
      if (end == std::string::npos)
        end = markers.size();
      const std::string item = markers.substr(at, end - at);
      if (!item.empty())
        g_marker_hashes.emplace_back(std::strtoull(item.c_str(), nullptr, 16), kind);
      at = end + 1;
    }
  }
  const std::string footer = REXCVAR_GET(street12_footer_glyphs);
  for (size_t at = 0; at < footer.size();) {
    size_t end = footer.find(',', at);
    if (end == std::string::npos)
      end = footer.size();
    if (end > at)
      g_footer_hashes.push_back(std::strtoull(footer.substr(at, end - at).c_str(), nullptr, 16));
    at = end + 1;
  }
  // The manual's footer groups: kinds 2, 3, ...
  const std::string groups = REXCVAR_GET(street12_manual_footer);
  for (size_t at = 0; at < groups.size() && 2 + g_footer_groups < kAdvancedKind;) {
    size_t end = groups.find(';', at);
    if (end == std::string::npos)
      end = groups.size();
    const std::string group = groups.substr(at, end - at);
    bool any = false;
    for (size_t g = 0; g < group.size();) {
      size_t e = group.find(',', g);
      if (e == std::string::npos)
        e = group.size();
      if (e > g) {
        g_marker_hashes.emplace_back(std::strtoull(group.substr(g, e - g).c_str(), nullptr, 16), 2 + g_footer_groups);
        any = true;
      }
      g = e + 1;
    }
    g_footer_groups += any ? 1 : 0;
    at = end + 1;
  }
  if (const std::string advanced = REXCVAR_GET(street12_advanced_marker); advanced.size() == 16)
    g_marker_hashes.emplace_back(std::strtoull(advanced.c_str(), nullptr, 16), kAdvancedKind);
  if (const std::string pairing = REXCVAR_GET(street12_pairing_marker); pairing.size() == 16)
    g_marker_hashes.emplace_back(std::strtoull(pairing.c_str(), nullptr, 16), kPairingKind);
  const std::string pairs = REXCVAR_GET(street12_glyph_pairs);
  for (size_t at = 0; at < pairs.size();) {
    size_t end = pairs.find(',', at);
    if (end == std::string::npos)
      end = pairs.size();
    const std::string item = pairs.substr(at, end - at);
    const size_t colon = item.find(':');
    if (colon != std::string::npos) {
      const uint64_t a = std::strtoull(item.substr(0, colon).c_str(), nullptr, 16);
      const uint64_t b = std::strtoull(item.substr(colon + 1).c_str(), nullptr, 16);
      g_pairs[a] = b;
      g_pairs[b] = a;
    }
    at = end + 1;
  }
  const std::filesystem::path dir = rex::filesystem::GetExecutableFolder() / "textures" / "replace";
  std::error_code ec;
  for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
    const std::string name = entry.path().filename().string();
    // <16 hex>.play.dds / <16 hex>.menu.dds
    if (name.size() != 16 + 9 || name.compare(16, 9, ".play.dds") != 0 && name.compare(16, 9, ".menu.dds") != 0)
      continue;
    const uint64_t hash = std::strtoull(name.substr(0, 16).c_str(), nullptr, 16);
    g_variant_files[hash][name[17] == 'p' ? 1 : 0] = entry.path();
  }
  const std::string manual = REXCVAR_GET(street12_manual_variants);
  for (size_t at = 0; at < manual.size();) {
    size_t end = manual.find(',', at);
    if (end == std::string::npos)
      end = manual.size();
    const std::string item = manual.substr(at, end - at);
    if (item.size() == 16) {
      const uint64_t h = std::strtoull(item.c_str(), nullptr, 16);
      const std::filesystem::path mfile = dir / (item + ".manual.dds");
      const std::filesystem::path afile = dir / (item + ".advanced.dds");
      if (std::filesystem::exists(mfile, ec))
        g_manual_files[h][0] = mfile;
      if (std::filesystem::exists(afile, ec))
        g_manual_files[h][1] = afile;
    }
    at = end + 1;
  }
  REXLOG_INFO("[street12] context controls: {} play markers, {} glyphs with variants (from {})", g_marker_hashes.size(),
              g_variant_files.size(), dir.string());
}

}  // namespace

// texture_tools.cpp: fast check whether a hash belongs to any marker, glyph, or context variant.
bool Street12IsKnownHash(uint64_t hash) {
  std::lock_guard lock(g_mutex);
  LoadOnce();
  for (const auto& [m, kind] : g_marker_hashes)
    if (m == hash) return true;
  if (g_pairs.count(hash) || g_variant_files.count(hash) || g_manual_files.count(hash))
    return true;
  return false;
}

// texture_tools.cpp: a texture's content hash, once per texture (under neither lock).
void Street12NoteTextureHash(uint32_t texture, uint64_t hash, uint32_t width, uint32_t height) {
  static const bool on = REXCVAR_GET(street12_context_controls);
  static const bool census = REXCVAR_GET(street12_texture_census);
  std::lock_guard lock(g_mutex);
  if (census && width <= 256 && height <= 256)
    g_census_names[texture] = hash;
  if (census)
    REXLOG_INFO("[census] texture {:08X} is {:016x} ({}x{})", texture, hash, width, height);
  if (!on)
    return;
  LoadOnce();
  rex::memory::Memory* memory = rex::Runtime::instance()->memory();
  const uint32_t* header = memory->TranslateVirtual<const uint32_t*>(texture + kFetchConstantOffset);
  if (g_manual_files.count(hash))
    g_manual_pending[texture] = hash;  // its variant is made when the replacement is in (Street12NoteTexturePatched)
  const uint64_t cur_frame = g_banjo_game_frames.load(std::memory_order_relaxed);
  for (const auto& [m, kind] : g_marker_hashes) {
    if (m != hash)
      continue;
    const int n = g_marker_count.load(std::memory_order_relaxed);
    int at = -1;
    // Update matching (texture, kind) in place, and invalidate stale entries at the same texture with a different kind.
    for (int i = 0; i < n; ++i) {
      if (g_markers[i].texture == texture) {
        if (g_markers[i].kind == kind) {
          at = i;
        } else {
          g_markers[i].texture = 0;
          g_markers[i].word1 = 0;
        }
      }
    }
    if (at < 0) {
      // Prefer empty slots, then freed/reused slots whose header[1] no longer matches word1.
      for (int i = 0; i < n && at < 0; ++i)
        if (g_markers[i].texture == 0)
          at = i;
      for (int i = 0; i < n && at < 0; ++i) {
        const uint32_t* h = memory->TranslateVirtual<const uint32_t*>(g_markers[i].texture + kFetchConstantOffset);
        if (h[1] != g_markers[i].word1)
          at = i;
      }
      if (at < 0 && n < kMaxMarkers) {
        at = n;
      } else if (at < 0) {
        // Never let play markers (kind 0) evict pairing, controls diagram, advanced card, or manual footer markers.
        for (int tries = 0; tries < kMaxMarkers; ++tries) {
          const int cand = g_marker_next;
          g_marker_next = (g_marker_next + 1) % kMaxMarkers;
          if (kind == 0 && g_markers[cand].kind != 0)
            continue;
          at = cand;
          break;
        }
        if (at < 0)
          continue;
      }
      REXLOG_INFO("[street12] {} marker {:016x} is texture {:08X} (frame {})",
                  kind == 0 ? "play"
                  : kind == 1 ? "glyph"
                  : kind == kAdvancedKind ? "advanced card"
                  : kind == kPairingKind ? "pairing"
                                         : "manual footer",
                  hash, texture, cur_frame);
    }
    NoteWatchedVa(texture);
    g_markers[at].texture = texture;
    g_markers[at].word1 = header[1];
    g_markers[at].kind = kind;
    if (at >= n)
      g_marker_count.store(at + 1, std::memory_order_release);
    if (kind == 0)
      g_marker_frame[0].store(cur_frame, std::memory_order_relaxed);
    else if (kind == 1 || kind == kPairingKind)
      g_marker_frame[0].store(0, std::memory_order_relaxed);  // instant drop to menu controls
  }
  const auto files = g_variant_files.find(hash);
  const auto pair = g_pairs.find(hash);
  if (files == g_variant_files.end() && pair == g_pairs.end())
    return;
  const int n = g_glyph_count.load(std::memory_order_relaxed);
  for (int i = 0; i < n; ++i)
    if (g_glyphs[i].texture == texture)
      return;  // known (a swapped header hashes as its partner: never registered twice)
  int slot = -1;
  for (int i = 0; i < n && slot < 0; ++i)
    if (g_glyphs[i].texture == 0)
      slot = i;  // a dropped entry
  if (slot < 0) {
    slot = n < kMaxGlyphs ? n : g_glyph_next;
    g_glyph_next = (slot + 1) % kMaxGlyphs;
  }
  Glyph& g = g_glyphs[slot];
  g = Glyph{};
  NoteWatchedVa(texture);
  g.texture = texture;
  g.hash = hash;
  for (const uint64_t f : g_footer_hashes)
    g.footer |= f == hash;
  std::memcpy(g.original, header, sizeof(g.original));
  for (int v = 0; v < 2; ++v) {
    std::memcpy(g.words[v], g.original, sizeof(g.original));
    if (files != g_variant_files.end() && !files->second[v].empty() &&
        !RenutTextureUploadVariant(files->second[v], g.original, g.words[v]))
      REXLOG_WARN("[street12] glyph {:016x}: {} not loaded", hash, files->second[v].filename().string());
  }
  if (slot >= n)
    g_glyph_count.store(slot + 1, std::memory_order_release);
  // A pair: each takes the other's own words for play, once both are known (they load together, as one UI package).
  if (pair != g_pairs.end()) {
    const int count = g_glyph_count.load(std::memory_order_relaxed);
    for (int i = 0; i < count; ++i) {
      Glyph& other = g_glyphs[i];
      if (i == slot || other.texture == 0 || other.hash != pair->second)
        continue;
      std::memcpy(g.words[1], other.original, sizeof(other.original));
      std::memcpy(other.words[1], g.original, sizeof(g.original));
      other.shown = -1;
      REXLOG_INFO("[street12] glyphs {:016x} and {:016x} (textures {:08X}, {:08X}) swap in the live match", hash,
                  other.hash, texture, other.texture);
    }
  }
  REXLOG_INFO("[street12] glyph {:016x} (texture {:08X}) known{}", hash, texture,
              files != g_variant_files.end() ? " (with its pack variants)" : "");
}

// texture_tools.cpp: the texture's header now draws its replacement (a marker may be replaced too: the pad diagram).
void Street12NoteTexturePatched(uint32_t texture) {
  std::array<uint32_t, 6> allow[2];
  int allow_count = 0;
  {
    std::lock_guard lock(g_mutex);
    rex::memory::Memory* memory = rex::Runtime::instance()->memory();
    const uint32_t* header = memory->TranslateVirtual<const uint32_t*>(texture + kFetchConstantOffset);
    const uint32_t word1 = header[1];
    const int n = g_marker_count.load(std::memory_order_relaxed);
    for (int i = 0; i < n; ++i)
      if (g_markers[i].texture == texture)
        g_markers[i].word1 = word1;
    // street12_manual_variants: [0] replacement, [1] manual variant, [2] advanced card variant.
    const auto pending = g_manual_pending.find(texture);
    if (pending != g_manual_pending.end()) {
      const auto files = g_manual_files[pending->second];
      g_manual_pending.erase(pending);
      const int count = g_manual_count.load(std::memory_order_relaxed);
      int slot = -1;
      for (int i = 0; i < count && slot < 0; ++i)
        if (g_manual[i].texture == texture || g_manual[i].texture == 0)
          slot = i;
      if (slot < 0 && count < kMaxManual)
        slot = count;
      ManualVariant v;
      v.texture = texture;
      std::memcpy(v.words[0], header, sizeof(v.words[0]));
      v.has[0] = true;
      bool any = false;
      for (int k = 0; k < 2; ++k) {
        if (files[k].empty() || slot < 0)
          continue;
        if (RenutTextureUploadVariant(files[k], v.words[0], v.words[k + 1])) {
          v.has[k + 1] = true;
          std::memcpy(allow[allow_count++].data(), v.words[k + 1], sizeof(v.words[k + 1]));
          any = true;
          REXLOG_INFO("[street12] texture {:08X}: {} {}", texture, files[k].filename().string(),
                      k == 0 ? "while the In-Game Manual's footer is drawn"
                             : "while an Advanced controls card is drawn");
        } else {
          REXLOG_WARN("[street12] texture {:08X}: {} not loaded", texture, files[k].filename().string());
        }
      }
      if (any) {
        NoteWatchedVa(v.texture);
        g_manual[slot] = v;
        if (slot >= count)
          g_manual_count.store(slot + 1, std::memory_order_release);
      }
    }
  }
  for (int i = 0; i < allow_count; ++i) {
    if (!RenutTextureAllowVariant(texture, allow[i].data()))
      REXLOG_WARN("[street12] texture {:08X}: context variant not accepted (not a replaced texture)", texture);
  }
}

// texture_tools.cpp (RenutTextureToolsBind): every SetTexture, before the bind reads the header.
void Street12GlyphBind(uint32_t texture) {
  static const bool census = REXCVAR_GET(street12_texture_census);
  static int s_live = -1, s_mode = -1;
  static uint64_t s_decay_frame = UINT64_MAX;
  const uint64_t frame = g_banjo_game_frames.load(std::memory_order_relaxed);
  const bool watched = MaybeWatchedVa(texture);
  if (!census && !watched) [[likely]] {
    if ((s_live <= 0 && s_mode <= 0) || frame == s_decay_frame) [[likely]]
      return;
    s_decay_frame = frame;
    const uint64_t last = g_marker_frame[0].load(std::memory_order_relaxed);
    const uint64_t shown = g_marker_frame[1].load(std::memory_order_relaxed);
    const uint64_t pair_f = g_marker_frame[kPairingKind].load(std::memory_order_relaxed);
    const int live = last && frame - last <= kLiveFrames && shown != frame && pair_f != frame ? 1 : 0;
    const int mode = live || (shown && frame - shown <= kLiveFrames) ? 1 : 0;
    if (live != s_live) {
      s_live = live;
      rex_input_set_layout_override(live);
      REXLOG_INFO("[street12] controls (frame {}): {}", frame,
                  live ? "live match (by position)" : "menus (A confirms, B goes back)");
    }
    if (mode != s_mode) {
      s_mode = mode;
      if (mode != live)
        REXLOG_INFO("[street12] glyphs: the match's buttons (a controls diagram on screen)");
    }
    return;
  }
  if (census) [[unlikely]] {
    std::lock_guard lock(g_mutex);
    const auto it = g_census_names.find(texture);
    if (it != g_census_names.end())
      ++g_census_counts[it->second];
    const auto now = std::chrono::steady_clock::now();
    if (g_census_start.time_since_epoch().count() == 0)
      g_census_start = now;
    if (now - g_census_start >= std::chrono::seconds(10)) {
      std::string line;
      for (const auto& [hash, count] : g_census_counts)
        line += fmt::format("{}{:016x}:{}", line.empty() ? "" : " ", hash, count);
      REXLOG_INFO("[census] 10 s of small textures bound: {}", line);
      g_census_counts.clear();
      g_census_start = now;
    }
  }
  const int markers = g_marker_count.load(std::memory_order_acquire);
  rex::memory::Memory* memory = rex::Runtime::instance()->memory();
  for (int i = 0; i < markers; ++i) {
    if (g_markers[i].texture == texture &&
        memory->TranslateVirtual<const uint32_t*>(texture + kFetchConstantOffset)[1] == g_markers[i].word1) {
      const int kind = g_markers[i].kind;
      uint64_t before = 0;
      if (kind == 0) {
        const uint64_t m1 = g_marker_frame[1].load(std::memory_order_relaxed);
        const uint64_t mp = g_marker_frame[kPairingKind].load(std::memory_order_relaxed);
        if (m1 != frame && mp != frame)
          before = g_marker_frame[0].exchange(frame, std::memory_order_relaxed);
      } else {
        before = g_marker_frame[kind].exchange(frame, std::memory_order_relaxed);
      }
      if (kind == 1 || kind == kPairingKind) {
        g_marker_frame[0].store(0, std::memory_order_relaxed);  // Select Sides / Controls diagram: always menu mode
      }
      if (kind == kPairingKind && (!before || frame - before > kPairingGapFrames)) {
        REXLOG_INFO("[street12] Select Sides entered (frame {}, tex {:08X}, prev_frame {}): the controller applet",
                    frame, texture, before);
        rex_input_show_controller_applet();
      }
      break;
    }
  }
  // Context diagram variants: [1] manual while manual footer is drawn, [2] advanced while Tactics line is drawn, else [0].
  if (const int manual = g_manual_count.load(std::memory_order_acquire)) {
    for (int i = 0; i < manual; ++i) {
      ManualVariant& v = g_manual[i];
      if (v.texture != texture)
        continue;
      uint32_t* header = memory->TranslateVirtual<uint32_t*>(texture + kFetchConstantOffset);
      bool valid = false;
      for (int k = 0; k < 3; ++k) {
        if (v.has[k] && std::memcmp(header, v.words[k], sizeof(v.words[k])) == 0) {
          valid = true;
          break;
        }
      }
      if (!valid) {
        v.texture = 0;  // another texture now
        break;
      }
      bool is_manual = g_footer_groups > 0;
      for (int k = 0; k < g_footer_groups; ++k) {
        const uint64_t seen = g_marker_frame[2 + k].load(std::memory_order_relaxed);
        if (!seen || frame - seen > 2)
          is_manual = false;
      }
      const uint64_t adv_seen = g_marker_frame[kAdvancedKind].load(std::memory_order_relaxed);
      const bool is_advanced = adv_seen && frame - adv_seen <= 2;
      int want = 0;
      if (is_manual && v.has[1])
        want = 1;
      else if (is_advanced && v.has[2])
        want = 2;
      if (want != v.shown || std::memcmp(header, v.words[want], sizeof(v.words[want])) != 0) {
        std::memcpy(header, v.words[want], sizeof(v.words[want]));
        v.shown = want;
      }
      break;
    }
  }
  const int glyphs = g_glyph_count.load(std::memory_order_acquire);
  if (!glyphs && !markers)
    return;
  s_decay_frame = frame;
  const uint64_t last = g_marker_frame[0].load(std::memory_order_relaxed);
  const uint64_t shown = g_marker_frame[1].load(std::memory_order_relaxed);
  const uint64_t pair_f = g_marker_frame[kPairingKind].load(std::memory_order_relaxed);
  const int live = last && frame - last <= kLiveFrames && shown != frame && pair_f != frame ? 1 : 0;
  const int mode = live || (shown && frame - shown <= kLiveFrames) ? 1 : 0;  // the glyphs
  if (live != s_live) {
    s_live = live;
    rex_input_set_layout_override(live);
    REXLOG_INFO("[street12] controls (frame {}): {}", frame,
                live ? "live match (by position)" : "menus (A confirms, B goes back)");
  }
  if (mode != s_mode) {
    s_mode = mode;
    if (mode != live)
      REXLOG_INFO("[street12] glyphs: the match's buttons (a controls diagram on screen)");
  }
  if (census && mode && !live) [[unlikely]] {  // diagnostic: the order of glyph and marker binds in a frame
    static uint64_t s_frame = 0;
    static int s_logged = 0;
    static std::string s_seq;
    if (frame != s_frame) {
      if (s_seq.find_first_not_of("DIAGRM ") != std::string::npos && s_logged < 12) {
        REXLOG_INFO("[census] frame {} binds: {}", s_frame, s_seq);
        ++s_logged;
      }
      s_seq.clear();
      s_frame = frame;
    }
    for (int i = 0; i < markers; ++i)
      if (g_markers[i].texture == texture)
        s_seq += "DIAGRAM ";
    for (int i = 0; i < glyphs; ++i)
      if (g_glyphs[i].texture == texture)
        s_seq += fmt::format("{:04x} ", g_glyphs[i].hash >> 48);
  }
  for (int i = 0; i < glyphs; ++i) {
    Glyph& g = g_glyphs[i];
    if (g.texture != texture)
      continue;
    uint32_t* header = memory->TranslateVirtual<uint32_t*>(texture + kFetchConstantOffset);
    if (std::memcmp(header, g.words[0], sizeof(g.words[0])) != 0 &&
        std::memcmp(header, g.words[1], sizeof(g.words[1])) != 0) {
      g.texture = 0;  // no longer this glyph (freed, the pointer another texture's): never written
      break;
    }
    // A controls diagram on screen (not the live match): the list beside it shows the match's buttons, the footer's
    // prompts (B back, A select: the menus' buttons) the menus' letters. The footer binds its glyphs last in the frame
    // (console, the Controls page, 2026-12-05: diagram, Y X B A, then B A), so a footer glyph's last bind (as many
    // binds as in the frame before) is the footer's; a list without that letter leaves it the only one. The fetch
    // constant is copied at each bind, so each bind can show its own.
    if (g.frame != frame) {
      g.last_binds = g.frame + 1 == frame ? g.binds : 0;
      g.binds = 0;
      g.frame = frame;
    }
    ++g.binds;
    const int want = mode && !live && g.footer && g.binds == g.last_binds ? 0 : mode;
    if (g.shown != want) {
      std::memcpy(header, g.words[want], sizeof(g.words[want]));
      g.shown = want;
    }
    break;
  }
}

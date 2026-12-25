// street12-nx (2026-11-28): Renut's hooks by guest address (banjo_renut_select.h's registry form). Every
// BANJO_RENUT_HOOK / _RAW registers its host thunk here at static initialisation; a module's bridge
// (src/renut_bridge/street12_renut_bridge_<target>.cpp) asks Street12RenutHookLookup for its address on the first call
// of each hooked function, after the configuration is read: a thunk while Renut draws, null (the game's original)
// otherwise.
#include <cstdint>
#include <mutex>
#include <unordered_map>

#include <rex/logging.h>
#include <rex/ppc.h>

#include "renut_engine/gpu/banjo_renut_select.h"

#if !REX_PLATFORM_SWITCH && defined(_WIN32)
// The module DLLs find the lookup in the executable (GetProcAddress), as their self-checks' bridge does.
#pragma comment(linker, "/EXPORT:Street12RenutHookLookup")
#endif

namespace {
struct Registry {
  std::mutex mutex;
  std::unordered_map<uint32_t, street12::RenutHookThunk> hooks;
  std::unordered_map<uint32_t, PPCFunc*> originals;  // the game's own function (the bridge's __imp__sub_X)
};
Registry& Hooks() {
  static Registry registry;  // constructed on first use: hooks register during static initialisation
  return registry;
}
}  // namespace

namespace street12 {
bool RegisterRenutHook(uint32_t address, RenutHookThunk thunk) {
  Registry& r = Hooks();
  std::lock_guard lock(r.mutex);
  r.hooks[address] = thunk;
  return true;
}
PPCFunc* RenutOriginal(uint32_t address) {
  Registry& r = Hooks();
  std::lock_guard lock(r.mutex);
  const auto it = r.originals.find(address);
  return it == r.originals.end() ? nullptr : it->second;
}
}  // namespace street12

// The bridge passes the game's own function with its first lookup: a hook may run it (street12::RenutOriginal), as a
// main-module hook calls __imp__sub_X, which the executable cannot name for a module's function.
extern "C" PPCFunc* Street12RenutHookLookup(uint32_t address, PPCFunc* original) {
  if (!banjo::renut_gpu::Active())
    return nullptr;
  Registry& r = Hooks();
  std::lock_guard lock(r.mutex);
  if (original)
    r.originals[address] = original;
  const auto it = r.hooks.find(address);
  if (it == r.hooks.end()) {
    REXLOG_WARN("[renut] street12 bridge: no hook registered at {:08X} (bridge and hook list out of step)", address);
    return nullptr;
  }
  return reinterpret_cast<PPCFunc*>(it->second);
}

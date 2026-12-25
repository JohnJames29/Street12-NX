// street12-nx (2026-11-28): a game's other module's side of the self-checks and censuses on the PC (compiled into each
// module DLL by app/CMakeLists.txt; src/cpu/street12_module_checks.h has the whole arrangement).
#include "street12_module_checks.h"

#if defined(_WIN32)

#include <windows.h>

#include <cstdint>

#define STREET12_EXPORT extern "C" __declspec(dllexport)

// The module's own counters and switches, the names its generated code uses.
STREET12_EXPORT volatile unsigned long long g_rex_ro_checked = 0;
STREET12_EXPORT volatile unsigned long long g_rex_promoted_calls = 0;
STREET12_EXPORT volatile unsigned long long g_rex_flush_flow_checked = 0;
STREET12_EXPORT volatile unsigned long long g_rex_r1_checked = 0;
STREET12_EXPORT volatile unsigned long long g_rex_lr_write_checked = 0;
STREET12_EXPORT volatile unsigned long long g_rex_stack_fwd_checked = 0;
STREET12_EXPORT volatile unsigned long long g_rex_call_fwd_checked = 0;
STREET12_EXPORT volatile unsigned long long g_rex_diet_census[6] = {};
STREET12_EXPORT volatile unsigned long long g_rex_nx_census[64] = {};
STREET12_EXPORT unsigned char g_rex_indirect_census = 0;
STREET12_EXPORT unsigned char g_rex_cas_census = 0;
thread_local int g_rex_poison_store = 0;  // the stale-read census's per-thread switch (a census build)

namespace {
template <class F>
F Host(const char* name) {
  return reinterpret_cast<F>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(nullptr), name)));
}

// At load (the game loads the module after the app's setup): the executable's census switches, and the counters
// registered for its reports.
const bool kRegistered = [] {
  if (auto switches = Host<unsigned (*)()>("Street12CensusSwitches")) {
    const unsigned s = switches();
    g_rex_indirect_census = (s & 1u) ? 1 : 0;
    g_rex_cas_census = (s & 2u) ? 1 : 0;
  }
  if (auto reg = Host<void (*)(const Street12ModuleCounters*)>("Street12RegisterModuleCounters")) {
    static const Street12ModuleCounters counters{&g_rex_ro_checked,      &g_rex_promoted_calls,
                                                 &g_rex_flush_flow_checked, &g_rex_r1_checked,
                                                 &g_rex_lr_write_checked, &g_rex_stack_fwd_checked,
                                                 &g_rex_call_fwd_checked, g_rex_diet_census,
                                                 g_rex_nx_census};
    reg(&counters);
  }
  return true;
}();
}  // namespace

// The checks and censuses, forwarded to the executable (its return-address lines then name this module's caller's
// caller; the census and the counts are the executable's).
#define STREET12_FORWARD(name, params, args)                                  \
  STREET12_EXPORT void name params noexcept {                                 \
    static const auto f = Host<void(*) params>(#name);                         \
    if (f) f args;                                                             \
  }
STREET12_FORWARD(RexFlushFlowMismatch, (int on), (on))
STREET12_FORWARD(RexR1Mismatch, (unsigned long long expected, unsigned long long got), (expected, got))
STREET12_FORWARD(RexLrWriteMismatch, (unsigned long long held, unsigned long long written), (held, written))
STREET12_FORWARD(RexStackFwdMismatch, (unsigned address), (address))
STREET12_FORWARD(RexCallFwdMismatch, (unsigned address, unsigned long long kept, unsigned long long loaded),
                 (address, kept, loaded))
STREET12_FORWARD(RexRoMismatch, (unsigned address), (address))
STREET12_FORWARD(RexPromotedMismatch, (unsigned target), (target))
STREET12_FORWARD(RexIndirectCensus, (unsigned function, unsigned site, unsigned target), (function, site, target))
STREET12_EXPORT void RexNxCasCensus(const void* word) {
  static const auto f = Host<void (*)(const void*)>("RexNxCasCensus");
  if (f) f(word);
}
STREET12_EXPORT void RexStaleHit(uint32_t ea, uint64_t value, int width) {
  static const auto f = Host<void (*)(uint32_t, uint64_t, int)>("RexStaleHit");
  if (f) f(ea, value, width);
}

#if defined(RENUT_MISS_CENSUS)
struct RexMissSite;
extern "C" {
STREET12_EXPORT RexMissSite* RexMissLast() {
  static const auto f = Host<RexMissSite* (*)()>("RexMissLast");
  return f ? f() : nullptr;
}
STREET12_EXPORT void RexMissHit(RexMissSite& site, uint32_t ea) {
  static const auto f = Host<void (*)(RexMissSite&, uint32_t)>("RexMissHit");
  if (f) f(site, ea);
}
STREET12_EXPORT void RexMissLoaded(RexMissSite& site, uint32_t ea, uint32_t value) {
  static const auto f = Host<void (*)(RexMissSite&, uint32_t, uint32_t)>("RexMissLoaded");
  if (f) f(site, ea, value);
}
STREET12_EXPORT void RexMissPrefetch(uint32_t ea) {
  static const auto f = Host<void (*)(uint32_t)>("RexMissPrefetch");
  if (f) f(ea);
}
STREET12_EXPORT void RexMissPrefetchFar(uint32_t ea) {
  static const auto f = Host<void (*)(uint32_t)>("RexMissPrefetchFar");
  if (f) f(ea);
}
STREET12_EXPORT void RexMissDcbt(RexMissSite& site, uint32_t ea) {
  static const auto f = Host<void (*)(RexMissSite&, uint32_t)>("RexMissDcbt");
  if (f) f(site, ea);
}
}  // extern "C"
void RexTextCensus(int kind, uint32_t n) {
  static const auto f = Host<void (*)(int, uint32_t)>("RexTextCensusHost");
  if (f) f(kind, n);
}
#endif

#endif  // _WIN32

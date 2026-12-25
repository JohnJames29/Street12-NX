// street12-nx (2026-11-28): renut.exe's side of the other modules' self-checks and censuses on the PC
// (src/cpu/street12_module_checks.h has the whole arrangement).
#include "street12_module_checks.h"

#if !REX_PLATFORM_SWITCH && defined(_WIN32)

#include <windows.h>
#include <psapi.h>

#include <atomic>
#include <cstdint>
#include <mutex>
#include <vector>

#include <rex/logging.h>

// The functions and switches a module's bridge looks up in the executable (GetProcAddress), exported without changing
// their definitions in src/cpu/banjo_codegen_checks.cpp.
#pragma comment(linker, "/EXPORT:RexFlushFlowMismatch")
#pragma comment(linker, "/EXPORT:RexR1Mismatch")
#pragma comment(linker, "/EXPORT:RexLrWriteMismatch")
#pragma comment(linker, "/EXPORT:RexStackFwdMismatch")
#pragma comment(linker, "/EXPORT:RexCallFwdMismatch")
#pragma comment(linker, "/EXPORT:RexRoMismatch")
#pragma comment(linker, "/EXPORT:RexPromotedMismatch")
#pragma comment(linker, "/EXPORT:RexIndirectCensus")
#pragma comment(linker, "/EXPORT:RexNxCasCensus")
#pragma comment(linker, "/EXPORT:RexStaleHit")
#pragma comment(linker, "/EXPORT:Street12RegisterModuleCounters")
#pragma comment(linker, "/EXPORT:Street12CensusSwitches")

extern "C" {
extern volatile unsigned long long g_rex_ro_checked;
extern volatile unsigned long long g_rex_promoted_calls;
extern volatile unsigned long long g_rex_flush_flow_checked;
extern volatile unsigned long long g_rex_r1_checked;
extern volatile unsigned long long g_rex_lr_write_checked;
extern volatile unsigned long long g_rex_stack_fwd_checked;
extern volatile unsigned long long g_rex_call_fwd_checked;
extern volatile unsigned long long g_rex_diet_census[6];
extern volatile unsigned long long g_rex_nx_census[64];
extern unsigned char g_rex_indirect_census;
extern unsigned char g_rex_cas_census;
}

namespace {
std::mutex g_mutex;
std::vector<Street12ModuleCounters> g_modules;

// Moves a module's count into the executable's: the module's counter is taken to zero with one exchange, so an
// increment made meanwhile stays for the next fold. The counters are plain lossy counts ("at least this many").
void Fold(volatile unsigned long long* from, volatile unsigned long long* to) {
  if (!from) return;
  auto* a = reinterpret_cast<std::atomic<unsigned long long>*>(const_cast<unsigned long long*>(from));
  const unsigned long long n = a->exchange(0, std::memory_order_relaxed);
  if (n) *to = *to + n;
}
}  // namespace

extern "C" void Street12RegisterModuleCounters(const Street12ModuleCounters* counters) {
  if (!counters) return;
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_modules.push_back(*counters);
  }
  // The module's load address, size and file, for tools/census_sites.py: the census sites are offsets from renut.exe's
  // base, and a site in a module DLL is named from that DLL's own debug information.
  HMODULE module = nullptr;
  if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                         reinterpret_cast<LPCWSTR>(const_cast<unsigned long long*>(counters->ro_checked)), &module)) {
    char path[MAX_PATH] = {};
    GetModuleFileNameA(module, path, MAX_PATH);
    MODULEINFO info{};
    K32GetModuleInformation(GetCurrentProcess(), module, &info, sizeof(info));
    REXLOG_INFO("[census] module image: {} at 0x{:X} size 0x{:X} (renut.exe at 0x{:X})", path,
                reinterpret_cast<uintptr_t>(info.lpBaseOfDll), static_cast<uint64_t>(info.SizeOfImage),
                reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)));
  }
}

extern "C" unsigned Street12CensusSwitches(void) {
  return (g_rex_indirect_census ? 1u : 0u) | (g_rex_cas_census ? 2u : 0u);
}

namespace street12 {
void FoldModuleCounters() {
  std::lock_guard<std::mutex> lock(g_mutex);
  for (const auto& m : g_modules) {
    Fold(m.ro_checked, &g_rex_ro_checked);
    Fold(m.promoted_calls, &g_rex_promoted_calls);
    Fold(m.flush_flow_checked, &g_rex_flush_flow_checked);
    Fold(m.r1_checked, &g_rex_r1_checked);
    Fold(m.lr_write_checked, &g_rex_lr_write_checked);
    Fold(m.stack_fwd_checked, &g_rex_stack_fwd_checked);
    Fold(m.call_fwd_checked, &g_rex_call_fwd_checked);
    for (int i = 0; i < 6; ++i) Fold(m.diet_census ? m.diet_census + i : nullptr, &g_rex_diet_census[i]);
    for (int i = 0; i < 64; ++i) Fold(m.nx_census ? m.nx_census + i : nullptr, &g_rex_nx_census[i]);
  }
}
}  // namespace street12

#else
namespace street12 {
void FoldModuleCounters() {}
}  // namespace street12
#endif

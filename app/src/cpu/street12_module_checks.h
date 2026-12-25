// street12-nx (2026-11-28): the generated-code self-checks and censuses of a game's other modules in the PC build.
//
// The post-codegen passes write calls to the app's check and census functions (RexR1Mismatch, RexIndirectCensus, ...)
// and increments of its counters (g_rex_r1_checked, g_rex_diet_census, ...) into the generated code
// (src/cpu/banjo_codegen_checks.cpp defines them in renut.exe). On the PC a game's other modules are DLLs
// (renut_fifadllzf_xex.dll), which cannot link against the executable's symbols: each module gets
// src/cpu/street12_module_checks.cpp, its own counters and flags, which copies the census switches from the
// executable when it loads, forwards the check and census calls to the executable's exports, and registers its
// counters; banjo::CodegenChecksReport folds every module's counts into the executable's before it reports
// (src/cpu/street12_module_checks_host.cpp). The Switch links the modules into the NRO, so none of this is built there.
#pragma once

extern "C" {

struct Street12ModuleCounters {
  volatile unsigned long long* ro_checked;
  volatile unsigned long long* promoted_calls;
  volatile unsigned long long* flush_flow_checked;
  volatile unsigned long long* r1_checked;
  volatile unsigned long long* lr_write_checked;
  volatile unsigned long long* stack_fwd_checked;
  volatile unsigned long long* call_fwd_checked;
  volatile unsigned long long* diet_census;  // [6]
  volatile unsigned long long* nx_census;    // [64]
};

// renut.exe: a module's counters, folded into the executable's at each report.
void Street12RegisterModuleCounters(const Street12ModuleCounters* counters);
// renut.exe: the executable's census switches, as CodegenChecksInit set them.
unsigned Street12CensusSwitches(void);  // bit 0 g_rex_indirect_census, bit 1 g_rex_cas_census

}  // extern "C"

namespace street12 {
// renut.exe: add every registered module's counts to the executable's counters (and take them from the module).
void FoldModuleCounters();
}  // namespace street12

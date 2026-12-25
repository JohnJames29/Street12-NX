// street12-nx (2026-11-29, console session 2: "verify actual stock clocks during testing"): the clocks the console
// really runs at, read from Horizon's clock service (clkrst, as sys-clk and switch_apm.cpp read them) once a second,
// and a log line every 10 s with each one's lowest and highest, the performance mode and the operation mode. A sys-clk
// profile or an overlay changing them shows here; so do the official boost mode of a blocking shader compile
// (banjo_deko3d_compile_wait_boost: CPU 1785) and the handheld GPU profile (banjo_gpu_boost: 460.8, an official apm
// configuration). Only reads. Off by default (2026-11-29): with it on, the console froze twice about 10-20 s after
// the game started (no ping), the first time it read the clocks; street12_clock_log = true only for a test that can
// afford a power cycle.
#include "street12_clocks.h"

#include <rex/cvar.h>
#include <rex/platform.h>
#include <rex/logging.h>

REXCVAR_DEFINE_BOOL(street12_clock_log, false, "Street12",
                    "street12-nx (2026-11-29): a [clocks] line every 10 s: the CPU, GPU and memory clocks read from "
                    "Horizon's clock service once a second (lowest / highest), the performance and operation modes. "
                    "Only reads");

#if REX_PLATFORM_SWITCH
#include <switch.h>

#include <algorithm>
#include <atomic>

namespace street12 {
namespace {

struct Range {
  u32 lo = 0xFFFFFFFFu, hi = 0;
  void Add(u32 hz) {
    lo = std::min(lo, hz);
    hi = std::max(hi, hz);
  }
  double LoMhz() const { return lo == 0xFFFFFFFFu ? 0.0 : lo / 1e6; }
  double HiMhz() const { return hi / 1e6; }
};

void ClockLoop() {
  if (R_FAILED(clkrstInitialize())) {
    REXLOG_WARN("[clocks] the clock service (clkrst) is not available: the clocks are not logged");
    return;
  }
  ClkrstSession cpu{}, gpu{}, emc{};
  const bool have_cpu = R_SUCCEEDED(clkrstOpenSession(&cpu, PcvModuleId_CpuBus, 3));
  const bool have_gpu = R_SUCCEEDED(clkrstOpenSession(&gpu, PcvModuleId_GPU, 3));
  const bool have_emc = R_SUCCEEDED(clkrstOpenSession(&emc, PcvModuleId_EMC, 3));
  for (;;) {
    Range c, g, m;
    for (int i = 0; i < 10; ++i) {
      u32 hz = 0;
      if (have_cpu && R_SUCCEEDED(clkrstGetClockRate(&cpu, &hz)))
        c.Add(hz);
      if (have_gpu && R_SUCCEEDED(clkrstGetClockRate(&gpu, &hz)))
        g.Add(hz);
      if (have_emc && R_SUCCEEDED(clkrstGetClockRate(&emc, &hz)))
        m.Add(hz);
      svcSleepThread(1000000000ll);
    }
    u32 perf_config = 0;
    ApmPerformanceMode perf_mode = ApmPerformanceMode_Invalid;
    if (R_SUCCEEDED(apmInitialize())) {
      apmGetPerformanceMode(&perf_mode);
      apmGetPerformanceConfiguration(perf_mode, &perf_config);
      apmExit();
    }
    const bool docked = appletGetOperationMode() == AppletOperationMode_Console;
    REXLOG_INFO("[clocks] last 10 s (clkrst, once a second): CPU {:.1f}-{:.1f} MHz, GPU {:.1f}-{:.1f} MHz, memory "
                "{:.1f}-{:.1f} MHz; {}, performance mode {} (configuration 0x{:08X})",
                c.LoMhz(), c.HiMhz(), g.LoMhz(), g.HiMhz(), m.LoMhz(), m.HiMhz(), docked ? "docked" : "handheld",
                int(perf_mode), perf_config);
  }
}

}  // namespace

void StartClockLog() {
  static std::atomic<bool> started{false};
  if (!REXCVAR_GET(street12_clock_log) || started.exchange(true))
    return;
  // A libnx thread at the application's lowest priority, not std::thread: a pthread created from the SDK's main
  // thread hung the whole process (the first build of this file: the console stopped answering at the game's start,
  // and Ryujinx closed 26 s in; masseffect_deferred_recording.cpp met the same).
  static Thread thread;
  if (R_SUCCEEDED(threadCreate(&thread, [](void *) { ClockLoop(); }, nullptr, nullptr, 0x10000, 0x3B, -2)))
    threadStart(&thread);
}

}  // namespace street12
#else
namespace street12 {
void StartClockLog() {}
}  // namespace street12
#endif

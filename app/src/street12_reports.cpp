// street12-nx (2026-11-28): the 10 s reports of the generated code's self-checks and censuses (banjo::CodegenChecksReport:
// the "[census]" and "[verify]" lines) when the SDK's emulated GPU draws (banjo_renderer = "emulated", the PC). Renut's
// renderer (banjo_renut_tuning.cpp) and banjo-nx's native renderer (me_native_system.cpp) call it from their own 10 s
// reports; with the emulated GPU nothing did, so a PC census run on the emulated path logged no CG-13 or near-exact
// line. FIFA Street's PC runs draw this way until Renut's hooks are at FIFA's addresses. src/renut_app.h starts it only
// when neither Renut nor the native renderer draws.
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "cpu/banjo_enhancements.h"

namespace street12 {
namespace {
std::mutex g_mutex;
std::condition_variable g_cv;
bool g_stop = false;
std::thread g_thread;
}  // namespace

void StartEmulatedReports() {
#if !REX_PLATFORM_SWITCH
  if (g_thread.joinable()) return;
  g_thread = std::thread([] {
    using clock = std::chrono::steady_clock;
    auto last = clock::now();
    std::unique_lock<std::mutex> lock(g_mutex);
    while (!g_cv.wait_for(lock, std::chrono::seconds(10), [] { return g_stop; })) {
      const auto now = clock::now();
      const double secs = std::chrono::duration<double>(now - last).count();
      last = now;
      lock.unlock();
      banjo::CodegenChecksReport(static_cast<int>(secs + 0.5));
      lock.lock();
    }
  });
  REXLOG_INFO("[street12] the self-check and census reports every 10 s (emulated GPU)");
#endif
}

void StopEmulatedReports() {
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_stop = true;
  }
  g_cv.notify_all();
  if (g_thread.joinable()) g_thread.join();
}
}  // namespace street12

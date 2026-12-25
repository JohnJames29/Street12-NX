// street12-nx (2026-12-24): the second thread of FFmpeg's VP6 decoder here (sdk/thirdparty/FFmpeg/libavcodec/
// vp6_rows.h): it renders a picture's rows while the decoding thread still reads the next ones. Used by
// street12_vp6_ffmpeg.cpp and tools/tests/vp6_bench.cpp.
#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

#ifdef __SWITCH__
#include <switch.h>
#endif

namespace street12::vp6 {

// One thread, made at the first picture and kept, asleep, for the program's life. One picture at a time: a second one
// decoded meanwhile (a key picture may overlap the end of the run before it) does without.
class Helper {
 public:
  static Helper& Get(int priority) {
    static Helper* const helper = new Helper(priority);  // never destroyed: its thread never ends
    return *helper;
  }

  bool Start(void (*work)(void*), void* arg) {
    {
      std::lock_guard lock(mutex_);
      if (taken_ || !made_) return false;
      taken_ = true;
      work_ = work;
      arg_ = arg;
    }
    wake_.notify_one();
    return true;
  }
  // The calling thread at the helper's priority until no thread has called this for a quarter of a second: a picture is
  // a chain of 23 jobs of the game's, and each waits for a thread that would otherwise come after all of the match's.
  void Raise() {
#ifdef __SWITCH__
    std::lock_guard lock(mutex_);
    used_ = std::chrono::steady_clock::now();
    s32 own = 0;
    if (!made_ || priority_ <= 0 || R_FAILED(svcGetThreadPriority(&own, CUR_THREAD_HANDLE)) || own <= priority_) return;
    const Handle thread = threadGetCurHandle();
    if (R_FAILED(svcSetThreadPriority(thread, u32(priority_)))) return;
    raised_.push_back({thread, own});
    wake_.notify_one();
#endif
  }
  void Finish() {
    std::unique_lock lock(mutex_);
    work_ = nullptr;  // not begun yet: it never will be
    done_.wait(lock, [this] { return !running_; });
    taken_ = false;
  }
  void Wait(int* v, int old) {
    waiting_.store(true, std::memory_order_seq_cst);
    {
      std::unique_lock lock(rows_mutex_);
      rows_.wait(lock, [&] { return __atomic_load_n(v, __ATOMIC_SEQ_CST) != old; });
    }
    waiting_.store(false, std::memory_order_relaxed);
  }
  void Wake() {
    if (!waiting_.load(std::memory_order_seq_cst)) return;
    { std::lock_guard lock(rows_mutex_); }
    rows_.notify_all();
  }

 private:
  explicit Helper(int priority) : priority_(priority) {
#ifdef __SWITCH__
    // A libnx thread, as the other threads of the port's own (banjo_pgo.cpp: a pthread made from a thread of the SDK
    // once hung the console), on any core but the system's.
    if (R_FAILED(threadCreate(&thread_, [](void* self) { static_cast<Helper*>(self)->Run(); }, this, nullptr, 0x10000,
                              priority > 0 ? priority : 0x3B, -2)))
      return;
    u64 cores = 0;
    svcGetInfo(&cores, InfoType_CoreMask, CUR_PROCESS_HANDLE, 0);
    if (cores & 7) svcSetThreadCoreMask(thread_.handle, -1, u32(cores & 7));
    made_ = R_SUCCEEDED(threadStart(&thread_));
#else
    std::thread([this] { Run(); }).detach();
    made_ = true;
#endif
  }
  void Run() {
    std::unique_lock lock(mutex_);
    for (;;) {
      if (raised_.empty()) {
        wake_.wait(lock, [this] { return work_ || !raised_.empty(); });
      } else if (!wake_.wait_for(lock, kIdle, [this] { return work_ != nullptr; }) &&
                 std::chrono::steady_clock::now() - used_ >= kIdle) {
#ifdef __SWITCH__
        for (const auto& [thread, own] : raised_) svcSetThreadPriority(thread, u32(own));
#endif
        raised_.clear();
      }
      if (!work_) continue;
      auto* const work = work_;
      void* const arg = arg_;
      work_ = nullptr;
      running_ = true;
      lock.unlock();
      work(arg);
      lock.lock();
      running_ = false;
      done_.notify_all();
    }
  }

  static constexpr std::chrono::milliseconds kIdle{250};
  const int priority_;
  std::vector<std::pair<uint32_t, int>> raised_;  // threads and their own priorities
  std::chrono::steady_clock::time_point used_{};
  std::mutex mutex_, rows_mutex_;
  std::condition_variable wake_, done_, rows_;
  void (*work_)(void*) = nullptr;
  void* arg_ = nullptr;
  bool taken_ = false, running_ = false, made_ = false;
#ifdef __SWITCH__
  Thread thread_{};
#endif
  std::atomic<bool> waiting_{false};
};

}  // namespace street12::vp6

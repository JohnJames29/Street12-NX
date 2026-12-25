// renut-ultimate (2026-12-13, game-code batch 3): the model behind miss_census.h. A measurement build only.
#if defined(RENUT_MISS_CENSUS)
#include "cpu/miss_census.h"
#include "cpu/miss_model.h"

#include <atomic>
#include <memory>
#include <vector>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <mutex>

struct RexMissLine {
  uint16_t off = 0xFFFF;
  const RexMissSite* by = nullptr;
  uint64_t misses = 0, lead = 0;
};
struct RexMissCold {
  uint32_t registered = 0, id = 0, trace = 0;
  uint64_t n = 0, l1 = 0, l2 = 0;
  uint64_t stall = 0;
  renut::miss::Stride stride;
  uint32_t last_ea = 0;
  int32_t step = 0;
  int32_t usual = 0;
  uint32_t usual_votes = 0;
  uint64_t regular = 0;
  uint32_t last_when = 0, gaps = 0;
  uint64_t gap = 0;
  uint32_t last_value = 0;
  int32_t value_step = 0;
  uint32_t value_old = 0;
  uint64_t value_regular = 0;
  uint32_t link = 0;
  uint64_t chained = 0;
  const RexMissSite* parent = nullptr;
  uint32_t parent_off = 0, parent_votes = 0, parent_tries = 0, parent_hits = 0;
  uint64_t behind = 0;
  RexMissLine lines[32];
  RexMissSite* next = nullptr;
};

namespace {

using namespace renut::miss;

#ifndef RENUT_MISS_L2_WAYS
#define RENUT_MISS_L2_WAYS 6
#endif
static_assert(RENUT_MISS_L2_WAYS >= 1 && RENUT_MISS_L2_WAYS <= int(kL2MostWays));
L2& SharedL2() {
  static L2* const l2 = [] {
    L2* l = new L2;
    l->ways = RENUT_MISS_L2_WAYS;
    return l;
  }();
  return *l2;
}

std::mutex g_mutex;
RexMissSite* g_sites = nullptr;
std::atomic<int64_t> g_next{0};

inline RexMissCold& EnsureCold(RexMissSite& s) {
  if (RexMissCold* c = s.cold) [[likely]] return *c;
  std::lock_guard<std::mutex> lock(g_mutex);
  if (!s.cold) {
    RexMissCold* c = new RexMissCold;
    c->registered = 1;
    c->next = g_sites;
    g_sites = &s;
    s.cold = c;
  }
  return *s.cold;
}

int64_t NowMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

// What each thread's model says in all: its cycles, the part it waited for loads, the part its prefetches waited.
struct Totals {
  uint64_t cycles = 0, waited = 0, prefetch_waited = 0, accesses = 0, prefetches = 0;
  Totals* next = nullptr;
};
Totals* g_threads = nullptr;

void Write() {
  std::lock_guard<std::mutex> lock(g_mutex);
  std::FILE* f = std::fopen("logs/miss_census.txt", "w");
  if (!f) return;
  uint32_t id = 0;
  for (RexMissSite* s = g_sites; s; s = s->cold->next) s->cold->id = ++id;
  for (const Totals* t = g_threads; t; t = t->next)
    if (t->accesses > 1000000)
      std::fprintf(f, "# thread: %llu accesses, %llu cycles, %llu waiting for loads, %llu in %llu prefetches\n", (unsigned long long)t->accesses,
                   (unsigned long long)t->cycles, (unsigned long long)t->waited, (unsigned long long)t->prefetch_waited, (unsigned long long)t->prefetches);
  std::fprintf(f, "# id file line accesses l1_misses waits_in_misses_worth 0 | step regular behind link chained value_step value_regular gap : offset misses lead by-id ...\n");
  for (RexMissSite* s = g_sites; s; s = s->cold->next) {
    const RexMissCold& c = *s->cold;
    std::fprintf(f, "%u %s %u %llu %llu %llu %llu", c.id, s->file, s->line, (unsigned long long)c.n, (unsigned long long)c.l1,
                 (unsigned long long)(c.stall / kMemoryCycles), 0ull);
    if (c.behind) {
      std::fprintf(f, " | %d %llu %llu %u %llu %d %llu %llu :", c.usual, (unsigned long long)c.regular, (unsigned long long)(c.behind / kMemoryCycles), c.link,
                   (unsigned long long)c.chained, c.value_step, (unsigned long long)c.value_regular,
                   (unsigned long long)(c.gap / (c.gaps ? c.gaps : 1)));
      for (const RexMissLine& l : c.lines)
        if (l.misses >= kMemoryCycles)
          std::fprintf(f, " %d %llu %llu %u", int(l.off), (unsigned long long)(l.misses / kMemoryCycles), (unsigned long long)(l.lead / l.misses), l.by->cold->id);
      std::fputs(" |", f);
      if (c.parent)
        std::fprintf(f, " ^ %u %u %u %u", c.parent->cold->id, c.parent_off, c.parent_hits, c.parent_tries ? c.parent_tries : 1);
    }
    std::fputc('\n', f);
  }
  std::fclose(f);
  f = std::fopen("logs/miss_silent.txt", "w");
  if (!f) return;
  std::fprintf(f, "# stores: file line runs l1_misses l2_misses changed_nothing\n");
  for (RexMissSite* s = g_sites; s; s = s->cold->next) {
    const RexMissCold& c = *s->cold;
    if (s->store && c.l1) std::fprintf(f, "%s %u %llu %llu %llu %llu\n", s->file, s->line, (unsigned long long)c.n, (unsigned long long)c.l1, (unsigned long long)c.l2, (unsigned long long)s->silent);
  }
  std::fclose(f);
}

void Register(RexMissSite& s) { (void)EnsureCold(s); }

thread_local Pointers<RexMissSite*> t_pointers;
using Source = Pointers<RexMissSite*>::Source;

void Charge(const Source& from, const RexMissSite* by, uint64_t cycles) {
  if (!from.site) return;
  RexMissCold& s = EnsureCold(*from.site);
  s.behind += cycles;
  RexMissLine* low = &s.lines[0];
  for (RexMissLine& q : s.lines) {
    if (q.off == from.off && q.by == by) {
      q.misses += cycles;
      q.lead += cycles * from.lead;
      return;
    }
    if (q.misses < low->misses) low = &q;
  }
  *low = {uint16_t(from.off), by, low->misses + cycles, from.lead * (low->misses + cycles)};  // the cheapest gives way
}

// The trace (miss_census.h). Each thread fills a block of its own; full blocks go into the file's order as they fill.
struct Access {
  uint32_t ea, value, what;  // what: the site's number (20 bits), 1 << 20 a store, 2 << 20 the game's own prefetch, the thread << 24
};
constexpr uint32_t kBlock = 2048;
constexpr size_t kTrace = size_t(36) << 20;  // accesses in a trace: 432 MB
std::atomic<int> g_tracing{0};               // the trace's number, 0: none
std::atomic<uint32_t> g_thread_numbers{0};
std::mutex g_trace_mutex;
std::vector<Access> g_trace;
uint32_t g_trace_sites = 0, g_traces = 0;
std::FILE* g_trace_names = nullptr;
struct TraceBlock {
  Access at[kBlock];
  uint32_t n = 0, thread = 0;
  int of = 0;
};
thread_local std::unique_ptr<TraceBlock> t_block;

void TraceFlush(TraceBlock& b) {
  std::lock_guard<std::mutex> lock(g_trace_mutex);
  const int now = g_tracing.load(std::memory_order_relaxed);
  if (b.of == now && now && g_trace.size() + b.n <= kTrace) {
    g_trace.insert(g_trace.end(), b.at, b.at + b.n);
    if (g_trace.size() + kBlock > kTrace) {
      char name[64];
      std::snprintf(name, sizeof(name), "logs/miss_trace_%d.bin", now);
      if (std::FILE* f = std::fopen(name, "wb")) {
        std::fwrite(g_trace.data(), sizeof(Access), g_trace.size(), f);
        std::fclose(f);
      }
      std::vector<Access>().swap(g_trace);
      if (g_trace_names) std::fflush(g_trace_names);
      g_tracing.store(0, std::memory_order_relaxed);
    }
  }
  b.n = 0;
}

void TraceAccess(RexMissSite& s, uint32_t ea, uint32_t kind) {
  const int now = g_tracing.load(std::memory_order_relaxed);
  if (!now) return;
  if (!t_block) {
    t_block = std::make_unique<TraceBlock>();
    t_block->thread = ++g_thread_numbers;
  }
  TraceBlock& b = *t_block;
  if (b.of != now) {
    b.of = now;
    b.n = 0;
  }
  RexMissCold& c = EnsureCold(s);
  if (!c.trace) {
    std::lock_guard<std::mutex> lock(g_trace_mutex);
    if (!c.trace) {
      if (!g_trace_names) g_trace_names = std::fopen("logs/miss_trace_sites.txt", "w");
      c.trace = ++g_trace_sites;
      if (g_trace_names) std::fprintf(g_trace_names, "%u %s %u\n", c.trace, s.file, s.line);
    }
  }
  if (b.n == kBlock) TraceFlush(b);
  b.at[b.n++] = {ea, 0, (c.trace & 0xFFFFFu) | ((kind | (s.store ? 1u : 0u)) << 20) | (b.thread << 24)};
}

// A trace asked for? Looked at with each report (30 s) and at every 4,096th miss in between.
void TraceAsked() {
  if (g_tracing.load(std::memory_order_relaxed)) return;
  std::FILE* f = std::fopen("logs/miss_trace.go", "r");
  if (!f) return;
  std::fclose(f);
  std::remove("logs/miss_trace.go");
  std::lock_guard<std::mutex> lock(g_trace_mutex);
  g_trace.reserve(kTrace);
  g_tracing.store(int(++g_traces), std::memory_order_relaxed);
}

// What to know again when the thread waits for an access: who made it, and the pointer its address came from.
struct Tag {
  RexMissSite* site = nullptr;
  Source from;
};
thread_local Thread<Tag> t_time;
thread_local Totals* t_totals = nullptr;

}  // namespace

#ifdef _WIN32
#define REX_MISS_EXPORT extern "C"
#pragma comment(linker, "/EXPORT:RexMissLast")
#pragma comment(linker, "/EXPORT:RexMissLoaded")
#pragma comment(linker, "/EXPORT:RexMissHit")
#pragma comment(linker, "/EXPORT:RexMissPrefetchFar")
#pragma comment(linker, "/EXPORT:RexMissPrefetch")
#pragma comment(linker, "/EXPORT:RexMissDcbt")
#pragma comment(linker, "/EXPORT:RexTextCensusHost")
#else
#define REX_MISS_EXPORT
#endif

thread_local RexMissSite* rex_miss_last = nullptr;

REX_MISS_EXPORT RexMissSite* RexMissLast() { return rex_miss_last; }

REX_MISS_EXPORT void RexMissLoaded(RexMissSite& s, uint32_t ea, uint32_t value) {
  RexMissCold& c = EnsureCold(s);
  const int32_t d = int32_t(ea - c.last_ea);
  if (d == c.step && d != 0) ++c.regular;
  if (d == c.usual) {
    ++c.usual_votes;
  } else if (c.usual_votes == 0) {
    c.usual = d;
    c.usual_votes = 1;
  } else {
    --c.usual_votes;
  }
  c.step = d;
  c.last_ea = ea;
  const uint32_t link = ea - c.last_value;
  if (link < 4096) {
    if (link == c.link) ++c.chained;
    c.link = link;
  }
  const uint32_t now = t_time.now, gap = now - c.last_when;
  if (gap < 20000) {
    c.gap += gap;
    ++c.gaps;
  }
  c.last_when = now;
  // the usual distance of the pointers themselves, by majority vote
  const int32_t vd = int32_t(value - c.last_value);
  if (vd != 0) {
    if (vd == c.value_step) {
      ++c.value_regular;
      ++c.value_old;
    } else if (c.value_old == 0) {
      c.value_step = vd;
      c.value_old = 1;
      c.value_regular = 1;
    } else {
      --c.value_old;
    }
  }
  c.last_value = value;
  if (g_tracing.load(std::memory_order_relaxed) && t_block && t_block->n) t_block->at[t_block->n - 1].value = value;
  if (value < 0x10000u || value >= 0xFFFF0000u) return;  // no address
  Register(s);
  t_time.Pointer(value);
  if ((c.n & 15) == 0) {
    ++c.parent_tries;
    if (const Source up = t_pointers.Find(ea, now); up.site) {
      if (up.site == c.parent && up.off == c.parent_off) {
        ++c.parent_votes;
        ++c.parent_hits;
      } else if (c.parent_votes == 0) {
        c.parent = up.site;
        c.parent_off = up.off;
        c.parent_votes = c.parent_hits = 1;
        c.parent_tries = 1;
      } else {
        --c.parent_votes;
      }
    }
  }
  t_pointers.Add(value, now, &s);
}

REX_MISS_EXPORT void RexMissHit(RexMissSite& s, uint32_t ea) {
  RexMissCold& c = EnsureCold(s);
  ++c.n;
  rex_miss_last = &s;
  TraceAccess(s, ea, 0);
  Thread<Tag>& t = t_time;
  if (!t_totals) {
    t_totals = new Totals;  // the writer may read it after the thread is gone
    std::lock_guard<std::mutex> lock(g_mutex);
    t_totals->next = g_threads;
    g_threads = t_totals;
  }
  t.Next([](const Tag& l, uint64_t stood) {
    EnsureCold(*l.site).stall += stood;
    Charge(l.from, l.site, stood);
  });
  const auto a = t.Access(SharedL2(), c.stride, ea);
  if (a.l1_miss) {
    Register(s);
    c.l2 += a.l2_miss;
    if ((++c.l1 & 0xFFF) == 0) {
      t_totals->cycles = t.cycles;
      t_totals->waited = t.waited;
      t_totals->prefetch_waited = t.prefetch_waited;
      t_totals->accesses = t.now;
      t_totals->prefetches = t.prefetches;
      TraceAsked();
      const int64_t now = NowMs();
      int64_t next = g_next.load(std::memory_order_relaxed);
      if (next == 0) {
        g_next.compare_exchange_strong(next, now + 30000);
      } else if (now >= next && g_next.compare_exchange_strong(next, now + 30000)) {
        Write();
      }
    }
  }
  if (s.store || !t.IsLate(a.ready)) return;  // the store buffer hides a store's miss
  Register(s);
  t.Wait(a.ready, {&s, t_pointers.Find(ea, t.now)});
}

REX_MISS_EXPORT void RexMissPrefetchFar(uint32_t ea) { t_time.PrefetchFar(SharedL2(), ea); }
REX_MISS_EXPORT void RexMissPrefetch(uint32_t ea) { t_time.Prefetch(SharedL2(), ea); }

REX_MISS_EXPORT void RexMissDcbt(RexMissSite& s, uint32_t ea) {
  TraceAccess(s, ea, 2);
  RexMissPrefetch(ea);
  RexMissPrefetch(ea + 64);
}

// What the byte loops skip (rex/ppc/byte_loops.h): strcmp, strlen, memcmp by length, for logs/miss_text.txt.
static std::atomic<uint64_t> g_text[3][33];
void RexTextCensus(int kind, uint32_t n) {
  if ((g_text[kind][n < 32 ? n : 32].fetch_add(1, std::memory_order_relaxed) & 0xFFFFF) != 0xFFFFF) return;
  if (std::FILE* f = std::fopen("logs/miss_text.txt", "w")) {
    for (int k = 0; k < 3; ++k) {
      std::fprintf(f, "%s:", k == 0 ? "strcmp" : k == 1 ? "strlen" : "memcmp");
      for (const auto& c : g_text[k]) std::fprintf(f, " %llu", (unsigned long long)c.load(std::memory_order_relaxed));
      std::fputc('\n', f);
    }
    std::fclose(f);
  }
}
REX_MISS_EXPORT void RexTextCensusHost(int kind, uint32_t n) { RexTextCensus(kind, n); }
#endif

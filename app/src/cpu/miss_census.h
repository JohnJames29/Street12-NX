// renut-ultimate (2026-12-13, game-code batch 3, idea 173): the cache-miss census (CMake RENUT_MISS_CENSUS, a PC census build).
// Every guest load and store of the generated code goes through a model of the Switch's caches (the Cortex-A57's 32 KB
// two-way L1 data cache a thread, the shared 2 MB sixteen-way L2), counted per source line: which guest instructions miss,
// and which misses a stride prefetcher already covers. And where each missing address came from: the last pointers a
// thread loaded are kept, and a miss at pointer + offset (0 to 4,095) is charged to the load that fetched the pointer, with
// its offset and how many accesses earlier the pointer was loaded. That is what a prefetch needs: which load's next value
// to look ahead at, and which lines behind it. miss_census.cpp writes logs/miss_census.txt; tools/miss_report.py reads it.
//
// A miss is not counted as one but by the time the thread would stand still for it, in misses' worth: the model has the
// processor's window (a load's result may be late for about 36 accesses before everything waits), its six line fill buffers
// and the lines on their way, so misses that overlap cost what the first one costs, and one behind a pointer that is itself
// late costs the whole chain. With RENUT_MISS_CENSUS_PREFETCH the rules of tools/prefetch_ahead.py go through it too: what
// is left is what the rules do not reach, and a prefetch that finds the buffers full waits as it does on the Switch.
//
// A trace: while logs/miss_trace.go exists, every access goes into logs/miss_trace_<N>.bin (and the file is removed once
// enough are in): 12 bytes each, the address, the value a 32-bit load got, the site, the kind and the thread; the sites'
// lines in logs/miss_trace_sites.txt. tools/miss_replay.cpp runs it through the same timing with any set of rules.
//
// Included at the end of the generated pch (tools/miss_census.py), after every step that defines an access macro. Run it
// with the copies off (banjo_cpu_enhancements = false), so every access is the generated code's own.
#pragma once
#if defined(RENUT_MISS_CENSUS)
#include <cstdint>

#include <simde/x86/sse4.1.h>

#include "cpu/miss_model.h"

struct RexMissCold;
// Compact per-site descriptor kept in .data (large guest modules have >2M sites; keeping full stats and lines[32] inline
// pushes renut_fifadllzf_xex.dll past Windows' 2 GB PE/COFF image limit). Full stats allocate lazily on first hit.
struct RexMissSite {
  const char* file;
  uint32_t line;
  uint32_t store = 0;          // 1 = store: the store buffer hides its misses, but a load onto the line waits
  uint64_t silent = 0;         // store: how often memory already held the value (logs/miss_silent.txt, idea 215)
  RexMissCold* cold = nullptr;
};
extern "C" {
void RexMissHit(RexMissSite& site, uint32_t ea);
void RexMissLoaded(RexMissSite& site, uint32_t ea, uint32_t value);
RexMissSite* RexMissLast();
}

// The access counted, and where it lies from base (with REX_PHYS_HOST_OFFSET, as the pch's own macros: without it the
// stores through the 0xE0000000 view land a page off on Windows, which the first census run's torn title picture showed).
#define REX_MISS_STORE_(T, SWAP, ea, y) ({ static RexMissSite rex_ms_{__FILE__, __LINE__, 1}; const T rex_mv_ = (T)SWAP(y); \
                                           const u32 rex_mea_ = (u32)(ea); RexMissHit(rex_ms_, rex_mea_); \
                                           REX_GUEST_VOLATILE T* const rex_mp_ = (REX_GUEST_VOLATILE T*)(base + rex_mea_ + REX_PHYS_HOST_OFFSET(rex_mea_)); \
                                           rex_ms_.silent += *rex_mp_ == rex_mv_; *rex_mp_ = rex_mv_; })
// A vector store takes its address through REX_RAW_ADDR like a vector load: the store itself tells which it was.
[[gnu::always_inline]] static inline void rex_miss_store_v_(const uint8_t* base, simde__m128i* p, simde__m128i v) {
  RexMissSite* const last = RexMissLast();
  if (last) {
    if ((size_t)((const uint8_t*)p - base) < 0x100002000ull) last->store = 1;
    if (last->store && simde_mm_movemask_epi8(simde_mm_cmpeq_epi8(*p, v)) == 0xFFFF) ++last->silent;
  }
  simde_mm_store_si128(p, v);
}
#define REX_MISS_(ea) ({ static RexMissSite rex_ms_{__FILE__, __LINE__}; const u32 rex_mea_ = (u32)(ea); \
                         RexMissHit(rex_ms_, rex_mea_); (size_t)rex_mea_ + REX_PHYS_HOST_OFFSET(rex_mea_); })
#undef REX_LOAD_U8
#undef REX_LOAD_U16
#undef REX_LOAD_U32
#undef REX_LOAD_U64
#define REX_LOAD_U8(x) (*(REX_GUEST_VOLATILE u8*)(base + REX_MISS_(x)))
#define REX_LOAD_U16(x) __builtin_bswap16(*(REX_GUEST_VOLATILE u16*)(base + REX_MISS_(x)))
#define REX_LOAD_U32(x) ({ static RexMissSite rex_ms_{__FILE__, __LINE__}; const u32 rex_mea_ = (u32)(x); \
                           RexMissHit(rex_ms_, rex_mea_); \
                           const u32 rex_mv_ = __builtin_bswap32(*(REX_GUEST_VOLATILE u32*)(base + rex_mea_ + REX_PHYS_HOST_OFFSET(rex_mea_))); \
                           RexMissLoaded(rex_ms_, rex_mea_, rex_mv_); rex_mv_; })
#define REX_LOAD_U64(x) __builtin_bswap64(*(REX_GUEST_VOLATILE u64*)(base + REX_MISS_(x)))
#undef REX_LOAD_D_U8
#undef REX_LOAD_D_U16
#undef REX_LOAD_D_U32
#undef REX_LOAD_D_U64
#define REX_LOAD_D_U8(r, d) REX_LOAD_U8((u32)(r) + (d))
#define REX_LOAD_D_U16(r, d) REX_LOAD_U16((u32)(r) + (d))
#define REX_LOAD_D_U32(r, d) REX_LOAD_U32((u32)(r) + (d))
#define REX_LOAD_D_U64(r, d) REX_LOAD_U64((u32)(r) + (d))
#undef REX_LOAD_D_U64_R
#undef REX_LOAD_D_U32_R
#define REX_LOAD_D_U64_R(r, d) REX_LOAD_D_U64(r, d)
#define REX_LOAD_D_U32_R(r, d) REX_LOAD_D_U32(r, d)
#undef REX_STORE_U8
#undef REX_STORE_U16
#undef REX_STORE_U32
#undef REX_STORE_U64
#define REX_STORE_U8(x, y) REX_MISS_STORE_(u8, , x, y)
#define REX_STORE_U16(x, y) REX_MISS_STORE_(u16, __builtin_bswap16, x, y)
#define REX_STORE_U32(x, y) REX_MISS_STORE_(u32, __builtin_bswap32, x, y)
#define REX_STORE_U64(x, y) REX_MISS_STORE_(u64, __builtin_bswap64, x, y)
#undef REX_STORE_D_U8
#undef REX_STORE_D_U16
#undef REX_STORE_D_U32
#undef REX_STORE_D_U64
#define REX_STORE_D_U8(r, d, y) REX_STORE_U8((u32)(r) + (d), y)
#define REX_STORE_D_U16(r, d, y) REX_STORE_U16((u32)(r) + (d), y)
#define REX_STORE_D_U32(r, d, y) REX_STORE_U32((u32)(r) + (d), y)
#define REX_STORE_D_U64(r, d, y) REX_STORE_U64((u32)(r) + (d), y)
// Vector accesses, dcbz and the atomics.
#undef REX_RAW_ADDR
#define REX_RAW_ADDR(x) (base + REX_MISS_(x))
// The game's own prefetches (dcbt, dcbtst): the 128 bytes of the 360's line, both halves; nothing waits for them.
extern "C" {
void RexMissPrefetch(uint32_t ea);
void RexMissDcbt(RexMissSite& site, uint32_t ea);
}
#undef REX_PREFETCH
#define REX_PREFETCH(x, write) ({ static RexMissSite rex_ms_{__FILE__, __LINE__}; RexMissDcbt(rex_ms_, (u32)(x) & ~127u); })
#define simde_mm_store_si128(p, v) rex_miss_store_v_(base, (simde__m128i*)(p), (v))
#endif

// banjo-nx (2026-10-16): two renderers in one NRO. `banjo_renderer` chooses at boot:
//   "native": banjo-nx's own native renderer (app/src/me), the default and the exact reference;
//   "renut":  Renut's Direct3D-level renderer (github.com/masterspike52/reNut, imported by tools/renut_gpu_import.py
//             into app/src/renut_engine/gpu), which runs N&B's Direct3D natively through plume: no PM4, no EDRAM tiles.
// Every hook of either renderer is always linked; each runs its renderer's code only when that renderer is chosen and
// the game's original function otherwise. At the addresses both hook (banjo_shared_hooks.h) banjo-nx's hook calls
// Renut's side, renut_native_sub_X, when Renut's renderer is chosen.
#pragma once

#include <cstddef>
#include <cstdint>

#include <rex/hook.h>
#include <rex/ppc.h>

namespace banjo::renut_gpu {

// banjo_renderer == "renut", read once (the choice holds for the session). banjo-nx (2026-10-19): inline, a byte load
// after the first call (every Direct3D hook asks).
namespace detail {
extern int8_t g_active;  // 1 renut, -1 not, 0 not read yet
bool LatchActive();
}  // namespace detail
inline bool Active() {
  const int8_t a = detail::g_active;
  return a ? a > 0 : detail::LatchActive();
}

// fable2-nx (2026-11-25, the emulated GPU's refresh rate of 0 and the game stopping after the intro): with Renut's
// renderer not chosen a hook calls the game's original (__imp__sub_X). The generated originals of hooked functions do
// not save and restore the non-volatile registers (the __savegprlr / __restgprlr calls are left out, their callers
// keep them), yet the generated caller of a hooked function reads them back after the call as the hook left them. So
// the original's own use of r14-r31 / f14-f31 leaked into its caller: CDevice::Initialize (sub_82BA0220) left r29 = 16
// in sub_82B69978, which then copied the refresh rate from 16 + 20 instead of XGetVideoMode's answer. The fallback
// keeps them, as the PowerPC ABI promises a caller.
struct PreservedNonVolatiles {
  PPCContext& ctx;
  PPCRegister gpr[18];
  PPCRegister fpr[18];
  explicit PreservedNonVolatiles(PPCContext& c) : ctx(c) {
    const PPCRegister* g = &ctx.r14;
    const PPCRegister* f = &ctx.f14;
    for (int i = 0; i < 18; ++i) {
      gpr[i] = g[i];
      fpr[i] = f[i];
    }
  }
  ~PreservedNonVolatiles() {
    PPCRegister* g = &ctx.r14;
    PPCRegister* f = &ctx.f14;
    for (int i = 0; i < 18; ++i) {
      g[i] = gpr[i];
      f[i] = fpr[i];
    }
  }
};
static_assert(offsetof(PPCContext, r31) - offsetof(PPCContext, r14) == 17 * sizeof(PPCRegister));
static_assert(offsetof(PPCContext, f31) - offsetof(PPCContext, f14) == 17 * sizeof(PPCRegister));

#if defined(RENUT_HOOK_BISECT)
// Port 746: whether the keys renut_hooks_off / renut_hooks_only leave this hook on (banjo_renut_select.cpp).
bool HookEnabled(const char *name);
#endif

}  // namespace banjo::renut_gpu

// katamari-nx (2026-10-30): Renut's hooks are written at N&B's addresses. Until each is moved to Beautiful Katamari's
// function (docs/katamari-notes.md, "Renut's renderer at Katamari's addresses"), KATAMARI_RENUT_HOOKS = 0 compiles the
// handlers but overrides no guest function: an N&B address is an unrelated function in this game.
#ifndef KATAMARI_RENUT_HOOKS
#define KATAMARI_RENUT_HOOKS 0
#endif
// katamari-nx: a hook tools/renut_hook_remap_katamari.py could not place in this game (no counterpart in XDK 2.0.5632,
// or not proven): the handler compiles, nothing is registered.
#define BANJO_RENUT_UNHOOKED_HOOK(subroutine, function) \
  [[maybe_unused]] static constexpr auto banjo_renut_unhooked_##subroutine = &function;
#define BANJO_RENUT_UNHOOKED_HOOK_SHARED(subroutine, function) BANJO_RENUT_UNHOOKED_HOOK(subroutine, function)
#define BANJO_RENUT_UNHOOKED_HOOK_RAW(subroutine) \
  [[maybe_unused]] static void banjo_renut_raw_##subroutine([[maybe_unused]] PPCContext& __restrict ctx, uint8_t* base)
#define BANJO_RENUT_UNHOOKED_HOOK_RAW_SHARED(subroutine) BANJO_RENUT_UNHOOKED_HOOK_RAW(subroutine)
#if !KATAMARI_RENUT_HOOKS
#define BANJO_RENUT_HOOK(subroutine, function) \
  [[maybe_unused]] static constexpr auto banjo_renut_unhooked_##subroutine = &function;
#define BANJO_RENUT_HOOK_RAW(subroutine) \
  [[maybe_unused]] static void banjo_renut_raw_##subroutine([[maybe_unused]] PPCContext& __restrict ctx, uint8_t* base)
#else
// street12-nx (2026-11-28): FIFA Street's Direct3D is in a module (fifadllzf.xex.dll): a DLL of its own on the PC,
// whose weak sub_X the executable cannot replace, and a relocatable object with its hidden symbols made local on the
// Switch (sdk/cmake/rexglue_switch.cmake). So a hook here defines no sub_X: it registers its host thunk under the
// guest address (src/renut_engine/gpu/street12_renut_hooks.cpp), and each module's bridge
// (src/renut_bridge/street12_renut_bridge_<target>.cpp, tools/street12_renut_bridge.py) defines the strong sub_X that
// calls the thunk while Renut draws, the game's original (__imp__sub_X) otherwise. Any module, the main one too.
namespace street12 {
using RenutHookThunk = void (*)(PPCContext&, uint8_t*);
bool RegisterRenutHook(uint32_t address, RenutHookThunk thunk);
// The game's own function at a hooked address (the module bridge hands it over with the hook's first lookup): a raw
// hook that adds to the original runs it with RenutOriginal(address)(ctx, base). Null before the first call.
PPCFunc* RenutOriginal(uint32_t address);
constexpr uint32_t RenutHookAddress(const char* name) {  // "sub_826FD4B8" -> 0x826FD4B8
  uint32_t v = 0;
  for (const char* p = name + 4; *p; ++p)
    v = v * 16 + uint32_t(*p <= '9' ? *p - '0' : (*p | 0x20) - 'a' + 10);
  return v;
}
}  // namespace street12

#define BANJO_RENUT_HOOK(subroutine, function)                                                        \
  static void banjo_renut_thunk_##subroutine(PPCContext& ctx, uint8_t* base) {                        \
    ::rex::ppc::HostToGuestFunction<function>(ctx, base);                                             \
  }                                                                                                   \
  [[maybe_unused]] static const bool banjo_renut_registered_##subroutine =                            \
      ::street12::RegisterRenutHook(::street12::RenutHookAddress(#subroutine), &banjo_renut_thunk_##subroutine);

// The banjo-nx form's "shared" hooks (banjo-nx's own renderer hooked the same address) are plain hooks here.
#define BANJO_RENUT_HOOK_SHARED(subroutine, function) BANJO_RENUT_HOOK(subroutine, function)

// Renut's raw hooks (the body follows the macro, as after REX_HOOK_RAW).
#define BANJO_RENUT_HOOK_RAW(subroutine)                                                              \
  static void banjo_renut_raw_##subroutine(PPCContext& ctx, uint8_t* base);                           \
  [[maybe_unused]] static const bool banjo_renut_registered_##subroutine =                            \
      ::street12::RegisterRenutHook(::street12::RenutHookAddress(#subroutine), &banjo_renut_raw_##subroutine); \
  static void banjo_renut_raw_##subroutine([[maybe_unused]] PPCContext& __restrict ctx, uint8_t* base)
#endif  // KATAMARI_RENUT_HOOKS

#define BANJO_RENUT_HOOK_RAW_SHARED(subroutine) \
  extern "C" void renut_native_##subroutine([[maybe_unused]] PPCContext& __restrict ctx, uint8_t* base)

// For banjo-nx's own renderer hooks, first thing in their body: with Renut's renderer chosen, Renut's side at a shared
// address (BANJO_RENUT_YIELD_SHARED) or the game's original (BANJO_RENUT_YIELD), and nothing of banjo-nx's renderer.
#define BANJO_RENUT_YIELD_SHARED(subroutine)                                           \
  if (::banjo::renut_gpu::Active()) {                                                  \
    renut_native_##subroutine(ctx, base);                                              \
    return;                                                                            \
  }
#define BANJO_RENUT_YIELD(subroutine)                                                  \
  if (::banjo::renut_gpu::Active()) {                                                  \
    __imp__##subroutine(ctx, base);                                                    \
    return;                                                                            \
  }

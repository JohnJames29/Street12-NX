// street12-nx (2026-11-28): a typed call of a guest function by its address, through the runtime's function table.
// REX_IMPORT names a host symbol, which the executable can link only for the main module's code; FIFA Street's
// Direct3D and allocator live in fifadllzf.xex.dll (a DLL of its own on the PC, a localized relocatable object on the
// Switch). The function table finds any loaded module's function: the same host function the game's own calls reach.
#pragma once

#include <cstdint>

#include <rex/hook.h>
#include <rex/system/function_dispatcher.h>
#include <rex/system/kernel_state.h>

namespace street12 {

template <typename Sig>
inline rex::ppc::ImportFunction<Sig> GuestFunction(uint32_t address) {
  PPCFunc* fn = rex::system::kernel_state()->function_dispatcher()->GetFunction(address);
  return rex::ppc::ImportFunction<Sig>{*fn};
}

}  // namespace street12

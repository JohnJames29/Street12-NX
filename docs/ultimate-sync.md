# Street12-NX and the ultimate base

The base commit this port's `ultimate` branch starts from, for `tools/ult_port_sync.py` (docs/building.md, section 7).

| | |
|---|---|
| Base repository | https://github.com/ChanseyIsTheBest/renut_nx_ultimate_base |
| Base commit | `5c5e409a9d31c5bc54c9ab34cb32f77b2c1c6a8d` |
| Base port | Ports 394-987 + PR #4/#5 (NFSMW 758-763, CPU/ReXGlue v0.15 764-773, Memory/Render/Trail 774-793, GPU/UAM 11-18 794-795, Ports 796-987 incl. batch8 906, MAKO/UAM 19 945-949, draw-thread host 950/959, call_reloads 975-977, Space Marine PR #4 985-987, masagrator PR #5) |
| Checked newest on | 2026-12-22 (synced from `f4ee8fea0aa1c6d7e7c41fb24e23538a18c8b05f` to `5c5e409a9d31c5bc54c9ab34cb32f77b2c1c6a8d`, 20 commits) |
| First commit of the branch | "The ultimate base at b724b9f66e84bc26cc0345c3bac82851983988af": the base's whole tree, every blob byte-identical to the base's (`git ls-files -s` compared: 24,348 files, 0 differences) |
| Original project | `C:\github\STREET12-NX`, branch `main` at `bf1ef9f` (never changed by the rebase) |

To take the base's later ports:

```
python tools/ult_port_sync.py --base <BASE_DIR> --port C:\github\STREET12-NX-ultimate --range 5c5e409a9d31c5bc54c9ab34cb32f77b2c1c6a8d..<new base commit> --dry-run
```

Then update the base commit above to the last port taken.

## Sync `f4ee8fea0` → `5c5e409a` (2026-12-22)

- **Merged:** 20 upstream commits (411 changed files: 11 docs, 4 skipped, 225 added, 133 direct copy, 29 clean merge, 9 conflicts / 12 blocks resolved preserving all Street12-NX invariants).
- **Resolved conflicts:** `app/src/renut_engine/gpu/d3d/hooks/device.cpp` (`HoldPresentAtQueue` + Port 984 `offsetof(m_ReferenceCount)`), `app/src/renut_engine/gpu/d3d/hooks/resource.cpp` (Port 950/959 `BANJO_RENUT_HOOK_RAW` on Street12 addresses), `app/src/renut_engine/gpu/render/draw.cpp` (Port 913 `renut_fetch_lead_guard` + suffix reuse & stream overlap), `app/src/renut_engine/gpu/render/graphics_options.cpp` (`< 1x` shadow clamp + Port 835 `pes13_offscreen_scale`), `sdk/src/input/switch/switch_input_driver.cpp` (Port 806 `static_assert` + kept `288796ed` removing `L+R+ZR` pairing shortcut), `sdk/include/rex/ppc/context.h` (`rex_street12_wait_until` + Port 801/908 Trail/runahead), `tools/post_codegen.py` (per-module path + Port 906 `codegen_batch8.py`), `app/src/cpu/hot/hand.txt` (kept Street12 15 lines), `tools/switch_shaders.ps1` (`$env:PY` + `$env:REX_PYTHON_DIR` + `-PcBuild`).
- **Fixes during sync:**
  - `sdk/src/ui/switch_perf.cpp:966`: added missing `)` in upstream PR #5 `if (R_SUCCEEDED(clkrstOpenSession(...))`.
  - `tools/run_ryujinx.ps1:31`: use `$env:PY` / `out\venv\Scripts\python.exe` instead of bare `python` (MSYS2 path mismatch).
  - `tools/emu_toml_check.py:51`: open with `encoding='utf-8-sig'` so UTF-8 BOM test TOMLs do not get a duplicate `renut_prefetch_selftest` key.
  - `app/cmake/banjo_renut_gpu.cmake`: add `-fno-lto` alongside `-Wa,-I${CMAKE_SOURCE_DIR}` on `shader_cache_switch.cpp` and `deko3d_glsl_switch.cpp` so Port 981 relative `.incbin` paths assemble at compile time rather than in `lto-wrapper`.
  - `app/src/cpu/hot/prefetch_ahead_fifadllzf.txt`: pruned 3 speculative rules at `8266F97C` (`path2`/`array`/`via`, `0xE16500000` fault in forced 720p Ryujinx runs).
- **Rebuilt & verified:**
  - UAM (`uam.exe` Patch 19 + Port 949): `uam_final_check_test.py --limit 50` passed (50 clean, 3/3 caught without guards).
  - 7 upstream unit tests passed (`codegen_batch8_test.py`, `quiet_card_clobber_test.py`, `fetchconv_raw_fold_test.py`, `pwl_exact_check.py`, `store_cards_dform_derived_test.py`, `batch8_load_unaligned_test.py`, `generic_drops_lists_test.py`).
  - ReXGlue + clean codegen + `post_codegen.py` (`call_reloads`: 2,833 forwarded across 101,946 functions; `unhooked_d3d_check`: 108,214 clean) + `prefetch_ahead.py --check` (603 rules).
  - Shaders (379 packaged into `deko3d_glsl.bin`; 1 pre-existing SPIRV-Cross exception on `ps_45CAA0A4813DE5FA`) and DKSH v2 cache (`7,734` built + `151` walked = `7,885` variants, `0` failed, 14.15 MB).
  - PC verify (`sync_5c5e409a_pc_verify`, 200 s, `-Every 40`): `2,697,807` `call_reloads`, `34,195,714` stack forwards, `286,952,851` folded loads, `58,376,650` promoted indirect calls — all `0` differences, `0` non-`ResolvePath` errors.
  - `BLUR_NX_R1_ASSUME=1` census (read-only): `fifadllzf` `99,031` (`97.15%`) → `101,439` (`99.52%`, `+2,408` funcs); kept **OFF** pending optional `REX_R1_CHECK` follow-up.
  - Switch LTO+PGO in-place (`pgo-inplace`, 875 `.gcda`s from 400 s `sync_pgo_gen` live 5v5 JC): `renut.nro` `119,680,304` B; `pgo_profile_check.py` exit `0` (`0` missing / `0` changed); `fixed_ctx_check.py` exit `0` (`108,930` funcs, `0` `x27`, `0` unbridged); `menu shortcut: controllers` absent.
  - Ryujinx matrix (emulator-only, NOT physical OLED validation): `sync_1080p_jc` (360 s, `1920x1080`, `ERR_COUNT=0`, `839` DKSH hits / `0` added / `0` live UAM compiles), `sync_720p_jc_res` (360 s, forced `1280x720`, `ERR_COUNT=0`, `8266F97C` fault gone), `sync_practice` (300 s, `ERR_COUNT=0`, marker `c14dad253414145a` confirmed).
- **Pending:** Physical Switch OLED stock-clock validation and C3C vs `B60/s064.txt` log comparison.

## Customized shared files (preserved during 3-way sync to `f4ee8fea0` / `5c5e409a`)
- `app/CMakeLists.txt` (`Street12-NX` / `JohnJames` / `0.91.0`, `RENUT_TOML_CHECK` for `street12_switch_defaults.toml` & `street12_switch.toml`)
- `app/src/renut_app.h` (`street12::ConfigureGameDataRoot`, `game/user/cache_root` overrides)
- `app/src/renut_engine/gpu/banjo_renut_select.h` (`street12::RegisterRenutHook` macros)
- `app/src/renut_engine/gpu/render/graphics_options.cpp` (`IsShadowMap` `< 1x` clamp)
- `app/src/renut_engine/gpu/render/draw.cpp` (`WriteBackResolvedTextureLocked`, `128x128` `center_sample`, `resolve_lost`, `street12_fetch_suffix_reuse`, `WatchStart`/`Street12WatchSwap`)
- `app/src/renut_engine/gpu/render/textures.h` (`resolve_lost`)
- `app/src/renut_engine/gpu/guest/guest_records.cpp` (`street12_renut_record_heap_mb` clamp)
- `app/src/renut_engine/gpu/d3d/*` (`d3d_native.h`, `d3d_native_state.cpp`, `hooks/{device,draw,resource,shader,state}.cpp` — XDK `2.0.20871` offsets & Street12 hooks with upstream improvements hand-ported)
- `sdk/include/rex/input/switch/switch_pairing_plan.h` (`enable_single_mode` per WOTW-NX)
- `sdk/include/rex/input/switch/switch_input_driver.h` & `sdk/src/input/switch/switch_input_driver.cpp` (`rex_input_set_layout_override`, `slot.layout`, `+`/`-` overlay preservation alongside Ports 694–695)
- `sdk/src/input/input_system.cpp` (`input_read_stats`), `sdk/src/system/xthread.cpp` (`rex_street12_wait_until`), `sdk/src/kernel/xboxkrnl/xboxkrnl_rtl.cpp` (`kernel_critsec_max_spin`)
- `tools/post_codegen.py` (`localized_<module>.txt` per-module hot copies), `tools/cg13_census.ps1` (`REX_PYTHON_DIR`)

## Line endings

The worktree has `core.autocrlf = false` in its own worktree config (`extensions.worktreeConfig`), so the base's
blobs stay byte-identical (the PC's system Git converts on checkout and on add, which changed 16,398 blobs of the base's
tree on the first try). The original project's checkout keeps its own setting.

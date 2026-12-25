# Street12-NX on the ultimate base: the game's notes

FIFA Street (2012), Xbox 360, title `4541097B`, media `78AA9072`, Direct3D 2.0.20764. What this game needs from the
base and what was done for it in the rebase (docs/ultimate-rebase-plan.md is the inventory, docs/street12-rebase-
progress.md the log, docs/street12-near-exact.md the not-exact census table). The original project's record of the
whole bring-up and every OLED measurement is its STATUS.md (`C:\github\STREET12-NX`).

## The player's install

Kept as the original's: the folder `sdmc:/switch/street12-nx/`, the NRO `street12-nx.nro`, the optional toml
`street12-nx.toml`, the game files in `GameData/` beside the NRO, the profiles in `street12-nx/` (unchanged path:
saves made by the original keep loading), the shader cache in `cache/`, logs in `logs/` and `logs/rex/`.

## The player's keys: the last release against the rebased build

The original's settings were compiled in (src/street_app.h `OnPreSetup` sets them as defaults when the toml does not
name them); a player's `street12-nx.toml` could override any key. The rebased build reads its toml with the base's
loader: a key it does not define is ignored with the log line `Config: unknown cvar '<name>'` (sdk/src/core/cvar.cpp).

| Last release's key | What it did | Base equivalent | What the rebased build does with the old line |
|---|---|---|---|
| `game_data_root`, `user_data_root`, `cache_root`, `update_data_root`, `metadata_root` | SD paths (the toml's value wins over the defaults) | the same SDK keys | reads it |
| `protect_zero` | guard page at guest address 0 (default true) | the same SDK key | reads it |
| `clock_no_scaling`, `clock_source_raw` | guest clock source | the same SDK keys | reads it |
| `input_xbox_layout` | A/B and X/Y as on an Xbox pad | the same SDK key | reads it |
| `audio_mute` | no audio output | the same SDK key | reads it |
| `input_switch_debug_shortcuts` | the debug overlay and the SDK's controller shortcuts | the base's game menu (A+B+X+Y+L+R, port 178) and shortcuts on release (port 206) | ignored, log line |
| `audio_volcado_inicio_s`, `audio_volcado_duracion_s` | PCM capture start and length | `audio_dump_s` (port 135's dumps) | ignored, log line |
| `audio_switch_diagnostics`, `street12_trace_audio_source` | audio callback and XMA source diagnostics | the base's audout and XMA counters in the profiler (ports 139, 153) | ignored, log line |
| `switch_subir_hilo_audio` (ON) | raise the threads feeding a waiting audio callback | `switch_thread_priorities` (port 109, by thread name) | ignored, log line |
| `street12_yield_gpu_fence` (ON) | yield in FIFA's render-thread fence poll | to decide with Renut (docs/ultimate-rebase-plan.md, list a) | ignored, log line, until decided |
| `street12_native_refcounts`, `street12_native_list_pop`, `street12_native_audio_filter` (off) | hand-written natives of five guest routines | the base's machine copies first (step 7) | ignored, log line, unless grafted |
| `street12_trace_game_timing` (off) | the simulation / render callback timing trace | grafted (planned) | read once grafted |
| `street12_sleep_frame_limiter`, `street12_pace_render_thread_30`, `street12_limit_guest_present_interval` (off) | pacing experiments that missed the target | none (left behind) | ignored, log line |
| `street12_log_allocation_failures`, `street12_trace_asset_stream`, `street12_trace_archive_reads` (off) | diagnostics | the base's I/O and allocation counters | ignored, log line |
| `deko_*` (`deko_present_interval`, `deko_readback_full_square_256/512`, `deko_refresh_linear_r8_atlas`, `deko_allow_invalid_texture_fetch`, the `deko_trace_*` and `deko_verbose_periodic_report`) | xbox360-nx renderer switches | Renut's (`banjo_deko3d_swap_interval` port 165 for the present interval; the rest have no counterpart: Renut works at the Direct3D level) | ignored, log line |
| `nfsmw_*` (`nfsmw_dk_perfil_gpu_s`, `nfsmw_dk_constantes_por_diferencias`, `nfsmw_dk_compilar_en_fondo`, `nfsmw_dk_geometria_muestreo`, `nfsmw_captura_*`) and `halo3_*` | xbox360-nx renderer switches and captures | Renut's (`renut_gpu_profile_counters` port 114, the captures' keys) | ignored, log line |
| `perfil_pilas.flag` (a file in logs/) | stack sampling on the console | the base's profiler (tools/profile_breakdown.py, port 83) | no effect |

## The modules

| Module | Image | Code | Role | Generated into |
|---|---|---|---|---|
| default.xex (`fifalauncherzf.exe`) | 0x82000000 + 0x1C0000 | .text 0x82050000 + 0x119748 | the launcher, its own D3D9 copy | app/generated (the main tree) |
| fifadllzf.xex.dll (`fifadllzf.tmp.dll`) | 0x82300000 + 0x1BC0000 | .text 0x82610000 + 0x164318C | the game: gameplay, UI, its own D3D9 2.0.20764, XAudio2, XMA | app/generated/fifadllzf |
| FootballCompEngzf.xex.dll | 0x88000000 + 0xB0000 | .text 0x88010000 + 0x5E86C | World Tour's competition engine, kernel imports only | app/generated/footballcompeng |

The generator writes each module's loaded image beside the main dump (`out/renut_image.bin`,
`out/renut_image.fifadllzf.xex.bin`, `out/renut_image.FootballCompEngzf.xex.bin`), byte-identical to the original
project's `.work/guest-image*.bin`.

## Code generation findings

- The Android config's 53,564 zero-word separators are left out (docs/street12-rebase-progress.md, 2026-11-28);
  app/config/fifadllzf_funcs.toml keeps the 3,591 entries that name code.
- 541 functions in fifadllzf's import-thunk / export range (0x83C529EC-0x83C53180) are warned "not in any code region":
  the words there are data (table pointers), not code.

## The modules in the base's passes and builds (rebase step 2)

- **Generation.** One manifest, three modules: the main tree in app/generated (default.xex), the others in
  app/generated/fifadllzf and app/generated/footballcompeng (a folder per [[modules]] entry). Every module takes the
  same audit-free codegen keys (config/street12_codegen_keys.toml).
- **Post-codegen.** tools/post_codegen.py in full on the main tree, then, for each module whose image dump and XEX
  are known from the manifest (`module_passes`), the whole script again on its folder with its own image
  (`--image out/renut_image.<XEX stem>.bin`) and XEX (`--xex`): every exact step, as a scratch run (no machine
  copies, no flavour file); its store cards at its end. Why: the game is in fifadllzf, not in the launcher the base
  would have treated as "the game" (the base gave other modules store cards only, dmc_devil-nx's port 335), and the
  image-reading steps (ro_constants, flush_mode_flow's entry modes, leaf_dead_stores, dead_ctx_defs) need the
  module's own image, not default.xex's. The machine copies of fifadllzf's hot functions (step 7) need
  localize_native.py and reg_liveness.py on its folder: not yet done.
- **Names.** Each module's files are named after the project (`renut_*`, port 186); the passes find them by that name
  in each folder. Generated function names are `sub_<address>`; the three modules' code ranges do not overlap.
- **Dispatch tables.** default.xex's table moved to 0x88190000 by the generator (docs/ultimate-rebase-plan.md, list c);
  fifadllzf's stays at its image end (0x83EC0000), FootballCompEngzf's at 0x880B0000.
- **Linking.** The PC: each module a SHARED library (renut_fifadllzf_xex.dll, renut_FootballCompEngzf_xex.dll beside
  renut.exe), loaded by name. The Switch: STATIC, merged with ld -r, its hidden symbols made local, its two entry
  points renamed per module and registered (sdk/cmake/rexglue_switch.cmake, rexglue_switch_link_module). A hook of a
  fifadllzf function (Renut's Direct3D hooks, the game timing trace) is compiled into that module's target.
- **Cross-module calls.** default.xex enters fifadllzf through XexLoadImage and the DLL's exports (resolved by the
  runtime at load), not by direct calls; indirect calls out of a module's code range go through
  rex::runtime::ResolveIndirectFunction, which searches every loaded module.

## The game's files by kind (rebase step 8, measured 2026-11-28)

104 files, 4,647.8 MB (the staged disc without `$SystemUpdate`). By first bytes:

| Kind | Files | Size | Note |
|---|---|---|---|
| EA BIG4 archives (`data0`-`data7.big`, `.bh` indexes) | 8 + 5 small `.big` in data/ | 4,107.9 MB | 39,053 entries, below |
| EA VP6 movies (`MVhd`, data/movies/*.vp6) | 19 | 471.2 MB | plus 61 inside the archives, 43.4 MB |
| `.cbac` (`chun`) | 2 | 29.1 MB | |
| fifadllzf.xex.dll, default.xex | 2 | 30.3 MB | never packed |
| other (fonts, UI scenes, game configs, nxeart) | 73 | 9.5 MB | small: plain |

Inside the archives (entry name's extension, first bytes): `.rx3` models and textures in EA's `chun` chunked form
16,857 entries 1,553.7 MB; `.sbs` / `.sbr` sound banks (`SBKS` / `SBKR`) 69 entries 1,600.5 MB; nested `.big` (`chun`)
8,588 entries 209.9 MB; `.mus` music 1 entry 188.6 MB; `.cbac` / `.cba` 1,841 entries 249.4 MB; `.dds` (`chun`)
10,228 entries 91.4 MB; `.vp6` 61 entries 43.4 MB; `.abk` 3 entries 4.2 MB; the rest under 5 MB.

None of these containers is among the base's stand-in kinds (docs/media-compression.md section 9: CRI SFD / USM, ASF
WMV3 / VC-1, Bink 1; RIFF XMA, Wwise, XACT, Blur's .baf, CRI ADX): EA VP6 movies need a VP6 player hook of this game's
own (the original project identified the VP6 decoder method at guest 0x8337CA00) and an H.265 writer for the MVhd
container; the sound banks need a reader of EA's SBK / SNR layout for an Opus stand-in; and the archives are mostly
already compressed (`chun`), so LZ4 / ZXC packing of them must be measured against the 95 % and 5 % rules before
anything is packed. Step 8 is left at this measurement and plan (docs/ultimate-rebase-plan.md).

## Renut at XDK 2.0.20764: first findings (rebase step 5)

- The base's per-XDK hook tables (tools/xdk_sigmatch.py: Katamari 2.0.5632, Poker Smash 2.0.6534) find no hook of
  either table exactly in fifadllzf: 120 and 132 leads from another XDK (each to be checked), 203 / 194 not found. The
  fuzzy matchers (renut_sigmatch.py, renut_best_match.py, d3d_align.py, renut_state_tables.py, arg_regs_compare.py)
  need a reference game's generated tree and image (Katamari's or N&B's), which are not on this PC.
- The Direct3D state tables, found by their shape (12-byte records {getter, setter, default}: two code addresses and a
  value that is not one): fifadllzf's render states at 0x83C75140 (101 records) and sampler states at 0x83C75600 (20);
  default.xex's at 0x82171258 (101) and 0x82171718 (20). 121 records, as at 2.0.11164 (Blur). The base's state hooks
  are by table index (`SetRenderStateHook<N>`, state.cpp's 233 lines), so they map by index once the index order of
  2.0.20764 is checked against the defaults.
- Both modules carry their own Direct3D: the launcher draws its own screens (data/launcher: a font and XUI scenes)
  before it loads the game module. Which device Renut serves, and when, is decided with the hooks.
- A lead for the Swap hook: ReStreet (FIFA's PC port) names fifadllzf's swap scheduler sub_8270F040 (the vblank
  "last swap + interval" from bits 8-11 of its argument).
- Checked: fifadllzf's render-state defaults by index equal the states the base's hooks name at those indexes (10
  ZEnable 1, 11 ZFunc 3, 14 CullMode 6, 17 BlendFactor 0xFFFFFFFF, 26 AlphaFunc 7, 34-35 stencil masks 0xFFFFFFFF,
  44 PointSize 1.0, 47 PointSizeMax 64.0, 53-56 ColorWriteEnable 0xF, 57 TessellationMode 1, ...): the index order
  is the base's, so each state hook's address is the table's getter / setter at its index. Indexes 0-9 share one
  getter / setter pair (0x827608B0 / 0x82E2E590): states with no device field. FIFA's Direct3D code lies around
  0x826FD000-0x82700000 in fifadllzf (the state setters).
- The state hooks' map (out/street12_state_hooks.json, not yet applied): 222 hooks (91 render-state setters and
  getters, 20 sampler-state setters and getters), all at distinct fifadllzf functions. The signature leads agree with
  it: Poker Smash's table gives 121 state leads, Katamari's 109, every one at the table's own address (0 disagree).
  Their 11 non-state leads (D3DArrayTexture_UnlockRect 0x82701188, D3DBaseTexture_GetLevelCount 0x827029E8,
  D3DConstantBuffer_Unlock 0x82705A48, D3DDevice_GetDeviceCaps 0x827031E8, D3DLineTexture_LockRect 0x82727E98,
  D3DResource_GetType 0x827054E8, D3DSurface_UnlockRect 0x827011A0, D3DVertexBuffer_Unlock 0x82705988,
  D3DVolume_LockBox 0x82702FE8, D3D_BlockSizeOfGpuFormat 0x826FA0A8, D3D_CDevice_BeginRingManual 0x82EF3E18) are
  candidates to check by their code. About 94 hooks remain to be found by hand (creation, draws, Swap / Present,
  Resolve, Clear, SetTexture, shaders, command buffers, tiling), then every hook's argument registers checked for
  LTCG-dropped arguments (xdk-notes.md) and the device layout of 2.0.20764 fixed in d3d.h.

## The modules' self-checks and censuses on the PC

The first PC link of renut_fifadllzf_xex.dll stopped on 10 undefined symbols (g_rex_r1_checked, RexR1Mismatch,
g_rex_ro_checked, RexRoMismatch, g_rex_indirect_census, RexIndirectCensus, g_rex_flush_flow_checked,
RexFlushFlowMismatch, g_rex_stack_fwd_checked, RexStackFwdMismatch): the checks the full post-codegen passes write into
the module's code, defined in renut.exe, which a DLL cannot link against. src/cpu/street12_module_checks.cpp gives each
module DLL its own counters and switches (copied from the executable when the module loads) and forwards the checks and
the indirect-call census to the executable's exports (src/cpu/street12_module_checks_host.cpp, linker /EXPORT
directives: the base's definitions unchanged); banjo::CodegenChecksReport folds every module's counts into the
executable's first, so the "[verify]" and "[census]" lines count all three modules. The module targets also get the
main generated target's census and relaxed-float settings (REX_DIET_CENSUS_ON on the PC, REX_SSASR_STALE_CENSUS,
SSASR_RELAXED_FLOATS's flags, the inline options), which the base gave renut_recomp alone. Not yet: the modules in the
Switch LTO (an ld -r merge of LTO objects needs its own check, step 9).

## The calling-convention censuses (rebase step 4)

- default.xex: the entry census ends "none" (1,573 pointer-reached functions; v96, v12, v11 read on entry, none of v0 /
  v32-v63); the exit census: 1,732 indirect call sites, 0 with an EXIT_DEAD register read after the call.
- FootballCompEngzf.xex.dll: entry "none" (352 pointer-reached functions, no vector register read on entry); exit: 824
  indirect call sites, 0 reads.
- fifadllzf.xex.dll: the entry census names one pointer-reached function reading scratch vectors on entry,
  0x83BACB18 (v32 and up; stored at 0x825FEA08 and three words of 0x83D538xx): a large vector routine (after
  __savegprlr and the XDK's VMX save helper) whose first uses of those registers are writes; the census's dataflow
  finds a path that reads them first. The exit census lists reads after indirect calls of a few scratch vectors at one
  site of 0x83220BD0. Both to be settled on the final tree (the base's remedy: the registers in
  app/config/scratch_vectors_read_on_entry.txt, which keeps them live at every indirect call; or
  SASRT_REG_LIVENESS_EXIT_ABI=0 / _HOOKS_ABI=0). They matter only once fifadllzf's machine copies are made (step 7):
  the module's passes run without reg_liveness.py today.

## Step 4 on fifadllzf, closed (2026-11-28)

- Entry census: one pointer-reached function reads scratch vectors on entry, sub_83BACB18 (v32-v40):
  app/config/scratch_vectors_read_on_entry.txt keeps them live at every indirect call (base port 224's list; exact).
- Exit census on the regenerated tree (tools/cc_exit_census.py, then tools/cc_exit_reads.py): 22 of 79,408 indirect
  sites, 7 forms, 31 reads:
  - r0 at 21 sites, every read a `twi 31,r0,22` (25 reads): FIFA's unconditional debug trap. TO = 31 traps whatever
    r0 holds; the value is never used. Value-independent.
  - v37, v38, v43, v44, v50, v52 at one site (sub_83220BD0): each "read" is a `vslo128 vD,vA,vB` writing that register.
    The generated code stores vD whole without loading it (simde_mm_vslo of vA and vB): the census's decoder counts
    vslo128's destination as an input. Not a read.
  - Before the regeneration it listed 50 sites; the other 28 came from two wrong pointer-function entries of mine
    (0x834EC25C, 0x83578798) that cut functions branching across them, now left out (app/config/fifadllzf_funcs.toml).
- Verdict: the exit ABI holds; SASRT_REG_LIVENESS_EXIT_ABI and _HOOKS_ABI stay at the base's defaults. FIFA has no
  setjmp / longjmp pair: the generator writes ppc_setjmp / ppc_longjmp for one, and none of the three trees has either.
- default.xex and FootballCompEngzf: none / 0 (earlier).

## PGO and LTO for the modules (step 9)

The base gave PGO and LTO to renut_recomp, renut, banjo_renut_gpu, plume and the SDK. FIFA's game code is in
fifadllzf, so app/CMakeLists.txt now gives the module targets the PGO options too (generate and use). Not LTO: a
module's objects go through ld -r and objcopy --localize-hidden (rexglue_switch_link_module), which need code, not
GIMPLE. A module in LTO would need the link step to run on fat objects or a partial LTO link (gcc -r -flto): a
candidate for after the first console profile, measured there.

## Step 10: the package and what an installer would need

Package: tools/package_switch.ps1 (FIFA's names), tomls from tools/make_street12_tomls.py (dist/switch/street12-nx),
README dist/switch/README.txt, console notes docs/street12-console-test.md. Two SD layouts: a test folder of its own
(sdmc:/switch/street12-nx-ultimate/, game files read from the player's /switch/street12-nx/GameData, the form the
original's own test packages used on the console) and the release's folder and name for later. Not built: the Switch
build needs DXC's SPIR-V output (the decision in docs/ultimate-rebase-plan.md).

The port has no web installer (PORT_INSTALLER: none) and the base's installer folder is not on this PC. What one needs
for this build (nothing changed anywhere):
- the layout above: street12-nx.nro and street12-nx.toml in sdmc:/switch/street12-nx/, the disc's files in GameData/
  (default.xex, fifadllzf.xex.dll, data/, nxeart/ and the rest, as the last release), the DLC folder with
  dlc/dlc_FootballCompEng/dlc/FootballCompEng/FootballCompEngzf.xex.dll (World Tour's module, aliased by
  src/street12_game.h);
- no title update and no .lz4b packs (FIFA's files are read plain);
- no media stand-ins: the base's kinds do not fit FIFA's containers (BIG4 archives holding the audio and VP6 movies,
  step 8's measurement above), so game.json would carry no movies or audio entries;
- the base's installer takes several games through game.json: FIFA would be one entry with the files above.

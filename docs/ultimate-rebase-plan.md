# Street12-NX on the ultimate base: the rebase plan and inventory

FIFA Street (2012), Xbox 360, title `4541097B`, media `78AA9072`, XEX version 3. The original project is
`C:\github\STREET12-NX` (branch `main`, never changed); this branch, `ultimate`, is a full rebase on
renut_nx_ultimate_base at `b724b9f` (docs/ultimate-sync.md), done by docs/rebasing-a-port-prompt.md. This page is the
inventory (step 1): what is grafted from the original project, what the base already has, what is left behind and why.
It is kept current as the rebase goes; the progress log is docs/street12-rebase-progress.md.

## Inputs, resolved from the machine (2026-11-28)

| Placeholder | Value | How it was found |
|---|---|---|
| GAME / SHORT | FIFA Street (2012) / `street12` | |
| PORT_DIR | `C:\github\STREET12-NX` | |
| SHIPPED | `main` at `bf1ef9f` ("Report XMA decode failures to the guest mixer"). No release tags. The latest NRO with an OLED gameplay record in STATUS.md is the list-pop build `C3AF4E81AC9308DDA8E9C6397A36B23665A6CCF2` (commit `91a2d74`'s source). | `git log`, STATUS.md "November 19 main-thread follow-up", `.work/checkpoints` |
| WORKTREE | `C:\github\STREET12-NX-ultimate`, branch `ultimate` | `git worktree add -b ultimate` |
| TITLE_ID | `4541097B` (alternates 4541097F, 4541096C, 45410967, 4541897D) | `tools/xex_info.py` on default.xex; game-revision.json |
| XDK | Direct3D **2.0.20764.0** (D3D9, D3DX9, XGRAPHC, XAUDIO2 2.0.20764.9) in both default.xex and fifadllzf.xex.dll; LIBCMT 2.0.11886; compiler 16.0.11886 | `tools/xex_info.py` on all three modules |
| GAME_FILES | `C:\github\STREET12-NX\.work\disc` (the fresh extraction of the ISO under `Game/`: 106 files, 104 staged), linked as `app/assets` by a directory junction | README.md, STATUS.md "Supplied disc" |
| UPDATE_AND_DLC | No title update. One DLC module on the disc: `dlc/dlc_FootballCompEng/dlc/FootballCompEng/FootballCompEngzf.xex.dll` (World Tour), which the game asks for by its root-level name | fifastreet_manifest.toml, src/street_app.h |
| REFERENCE_NRO | `C:\github\STREET12-NX\.work\checkpoints\oled-native-list-pop\fifastreet.nro`, SHA-256 `d67859a0e5d3a3c45699806d59b7476c3a3a1ea3655ac7eaf1c649a1f8df107d` (122,579,141 bytes; its ELF beside it). Later builds exist without a documented OLED gameplay record: `oled-fused-guest-lock` (`27b6efb1...`, uncommitted source, a live match capture) and `oled-xma-status-bf1ef9f` (`fe57a3b6...`, HEAD's source, not run on the console) | STATUS.md, the checkpoints' game-identity.json |
| PLAYER_FILES | `sdmc:/switch/street12-nx/`: `street12-nx.nro`, optional `street12-nx.toml`, `GameData/` (the 104 disc files), profiles in `street12-nx/`, the shader cache in `cache/`, logs in `logs/` and `logs/rex/` | README.md, tools/Stage-SD.ps1 |
| SD_FOLDER | `sdmc:/switch/street12-nx` (isolated test builds used `sdmc:/switch/street12-test-<id>`) | README.md, .work/oled-remote/Oled.ps1 |
| CONSOLE_IP | `192.168.100.117` (sys-autopilot with an authenticated token, not sys-botbase / sys-ftpd-light; the base's switch_remote.py speaks the latter) | .work/oled-remote/address.txt, Oled.ps1 |
| RYU_FROM | `C:\github\STREET12-NX\.deps\emulator\ryujinx\build\portable` (portable Ryujinx with its own dotnet; 9.6 GB of it is a full copy of the game files on its SD) | .work/emu/Run-PlayCheck.ps1 |
| RYU_NEW | `C:\github\STREET12-NX-ultimate\out\ryu-ult` (system, keys, firmware, Config.json from RYU_FROM; the game files by junction / hard links) | made in step 5 |
| PORT_DOCS | `STATUS.md` (488 lines, the whole bring-up and every OLED measurement), `README.md`; no separate docs folder | |
| PORT_INSTALLER | none | |
| CENSUS_SCENES | Practice Arena, five-a-side matches, World Tour matches, physics-heavy play, replays, cutscenes, a long session | the user's list |
| BASE_DIR | `C:\github\renut_nx_ultimate_base` (cloned 2026-11-28, read-only) | |
| INSTALLER_DIR | not on this PC; no download allowed: listed, not used | |
| RENDERDOC_DIR | not on this PC (no RenderDoc install found on C: or D:); no download allowed | searched Program Files, user folders, D: |

### This PC's toolchain (out\pc_env_local.bat, not committed)

The base's scripts name the base author's VS 18 Build Tools, MSYS2 clang 22 and `C:\Python314`. This PC has VS 2022
Build Tools (MSVC 14.44, Windows SDK 10.0.26100, CMake 3.31.6, Ninja 1.12.1), clang 19.1.5 in VS, a local llvm-mingw
with clang 23.1.1 (in another project's tools folder, used read-only), devkitA64 GCC 16.1.0 with libnx and deko3d, and
Python 3.14.8 without `xxhash` or `Pillow`. Nothing was downloaded:

- clang 23.1.1 drives the MSVC ABI (`-target x86_64-pc-windows-msvc`), linked by its own lld under the name
  `lld-link` (a hard link in `out\toolchain`). The host generator `sdk\out\win-amd64\rexglue.exe` built with it.
- `out\venv` (Python 3.14.8, `--without-pip`) holds an `xxhash` stand-in: ctypes over the SDK's own
  `sdk/thirdparty/xxHash/xxhash.h` built as a DLL (checked against the reference vectors: XXH3_64, XXH64 and XXH32
  of the empty input, XXH3_64 of "a"), and a `.pth` to a leftover CPython 3.14 site-packages on this PC with
  Pillow 12.2 and numpy 2.4.
- Committed: the scripts read those folders from `out\pc_env_local.bat` and keep the base's values when it is absent
  (handoff candidate for the base).

## Lineage

- The original project is its own code on two pinned upstreams, not on banjo-nx / renut-nx: the Switch SDK
  [nx-mod/rexglue-sdk-nx](https://github.com/nx-mod/rexglue-sdk-nx) at `678f3ff` and the renderer
  [nx-mod/xbox360-nx](https://github.com/nx-mod/xbox360-nx) at `f1384c6` (a Xenos command-ring emulator on deko3d with
  run-time GLSL translation of the shaders the game submits), applied with 60 patches (`patches/`), plus the MIT title
  configuration of the FIFA Street Android port.
- Common ancestor with the base: the ReXGlue SDK v0.10.0 at `c94f5eb` (the original's manifest says "Generated by ReXGlue
  v0.10.0.2-dev.gc94f5eb"; the base's sdk/README.md names the same commit). Both Horizon layers descend from
  StevensND's nfsmw-nx.
- The base never took work from Street12-NX (no mention of the port in the base). It did take nx-mod/rexglue-sdk-nx
  pieces through tw2de_nx: ports 143 (kernel fixes, `kernel_scatter_read_offset_zero`), 144 (codegen: spin hints,
  `vupkd3d_exact`) and 146 (`crt_xmemcpy_as_memmove`, runtime speed-ups).
- So there is no shared Street12-NX commit to diff against: every piece below is sorted on its own.

## The big difference: the renderer

The original draws through xbox360-nx, which reads the Xenos command ring and translates each shader as it is
submitted. The base's Switch build draws only through Renut, the Direct3D-level renderer (NVK is not linked; the
emulated Xenos GPU and Renut on Vulkan get stub entry points), so Renut's hooks must sit on FIFA's own Direct3D
functions at XDK 2.0.20764. The game code that draws is in `fifadllzf.xex.dll` (its own statically linked D3D9);
`default.xex` is a launcher (`fifalauncherzf.exe`) with its own D3D9 copy. Every xbox360-nx patch of the original is
therefore left behind as code; the picture problems each one fixed are FIFA facts that Renut must be checked against
(list "FIFA picture facts" below).

The PC build without Renut (`RENUT=OFF`) draws through the SDK's emulated GPU on D3D12: the intermediary step that
reaches gameplay and runs the censuses before Renut's hooks are placed.

## a. This game's own layer: grafted (one commit each)

| Piece | Original file(s) | Where it goes | Why |
|---|---|---|---|
| The manifest and its three modules | fifastreet_manifest.toml | app/renut_manifest.toml with `[[modules]]` for fifadllzf and FootballCompEngzf (relative paths, no local paths committed) | the game's code |
| Function boundaries and overrides | `.deps/fifa-android/game-template/config/fifadllzf_overrides.toml` (57,172 lines, MIT, from the FIFA Street Android port) and `footballcompeng_overrides.toml` | app/config/fifadllzf_funcs.toml, app/config/footballcompeng_funcs.toml, with the Android port's credit | the generator's evidence for this game's functions |
| Game paths and the DLC alias | src/street_app.h `OnConfigurePaths` (`GameData` beside the NRO), `OnFinalizePaths` (toml roots), `OnLoadXexImage` (`game:\FootballCompEngzf.xex.dll` -> its DLC folder) | app/src/street12_game.cpp | the player's install layout; World Tour loads the DLC module by its root-level name |
| The NRO build ID line | src/street_app.h `OnPreSetup` | app/src/street12_game.cpp | matches a console log to its NRO |
| The USB camera stubs | src/usb_camera.cpp (`XUsbcamGetState`, `XUsbcamSetConfig` return 0) | app/src/street12_game.cpp | fifadllzf imports XCAM; disconnected camera (from the Android port) |
| Controller slot order | src/switch_slot_assignment.h | checked against the base's input (ports 46, 55, 60, 220, 290) first; grafted only if the base has no equal | four-player five-a-side |
| The player's folder, NRO and toml names | CMakeLists.txt (`street12-nx`), README.md | app CMake: NRO `street12-nx.nro`, toml `street12-nx.toml`, folder `/switch/street12-nx` | the player's install must keep working |
| The icon | none (the libnx default) | none | |

Game-specific native replacements and title hooks (all opt-in in the original, all off by default there):

| Piece | Guest addresses | Status in the original | Plan |
|---|---|---|---|
| Native reference counts (`street12_native_refcounts`) | 0x833DB120 / 0x833DB148, 0x82AF5260 / 0x82AF5288 | off by default; host differential tests; OLED A/B inconclusive (+9 % in one unmatched pair) | the base's machine copies of the same functions first (step 7, guest atomics stay as they are since port 70); graft the hand form only where the copies do not cover it, against the generated code |
| Native list pops (`street12_native_list_pop`) | 0x8345C210, 0x826BBA58 | off; differential tests | the same |
| Native audio filter (`street12_native_audio_filter`) | 0x83272600 | off; 9,600 differential trials | the same |
| Render-fence yield (`street12_yield_gpu_fence`, ON in the original) | the render thread's fence poll | ON: restored continuous EA logo PCM on the OLED | Renut has no ring the poll waits on (D3D fences answer from the hooks): check whether the game still spins there with Renut; the base's spin-hint yield (port 144) and polling back-off (port 56) first |
| Frame-limiter sleep, 30 Hz render pacing, guest present interval | frame_pacing.cpp | off (experiments that missed the target) | left behind (see b/c) |
| Game timing trace (`street12_trace_game_timing`) | 0x82620298 (simulation), 0x82620AE8 (render), 0x82942870 (match accumulator) | off; the measurement of the slow-motion matches | grafted as a diagnostic: it is the one measure of simulation speed this game has |

## b. General work the base already has in some form: left behind

(Each original patch, its base form. Checked against the base's code as the rebase reaches it; a row marked
"to check" is confirmed when its area runs.)

| Original | What it did | Base's form |
|---|---|---|
| xbox360-nx and its 22 `deko-*` patches, `switch_deko_fence_import.cpp` | the whole Xenos ring renderer | Renut on deko3d (ports 1-43 onward); the FIFA picture facts below are checked on it |
| `input-device-synchronization` | the input system under one lock | port 46 |
| `switch-lock-free-guest-clock`, `preserve-guest-clock-ticks` | guest clock reads without the mutex | ports 47-48 (the guest clock's shorter read); to check: the 19.2 -> 50 MHz conversion |
| `switch-signaled-multiple-waits` | multiple-object waits woken by signals | ports 59 (waits without heap allocations), 65 (event waits on an address); to check: the 1 ms sleep the original found |
| `switch-audio-pump-refill`, `switch-audio-rearm-idle-wait` | audio refill and the worker's idle wakeup | ports 56 (audio keeps going when the output stalls), 135 (pump), 283 (refused audout buffers); to check |
| `switch-xma-preserve-consumer-cursor`, `switch-xma-resume-input-packet`, `switch-xma-report-decode-error`, `switch-xma-nonblocking-disable` | four XMA context fixes found in FIFA's mixer | ports 134 (XMA frame cache v2), 198 (deadpool-nx's XMA freeze fixes: a disable during a worker's decode), 278; to check each against FIFA's mixer: these were FIFA's own audio findings (handoff candidates if the base's form misses one) |
| `save-flush-errors` | a failed flush is an error to the guest | ports 203, 330 (atomic saves); to check |
| `file-read-position`, `publish-file-io-status-before-completion` | file position and I/O status order | ports 313 (deadpool-nx: the read position, the overlapped result last) |
| `load-posix-guest-modules`, `resolve-recompiled-module-path` | DLL modules loaded and found | ports 57 (modules by file name), 334-357 (dmc_devil-nx: static modules) |
| `host-keyboard-keystrokes`, `input-any-user-keystroke`, `keystroke-user-on-success` | keystrokes for any user | ports 159 (PC keystrokes), 217, 220; to check: FIFA asks XamInputGetKeystrokeEx for any user |
| `switch-isolate-controller-sources`, `switch-opt-in-debug-shortcuts`, `switch-overlay-input-focus` | input sources and overlay focus | ports 206 (shortcuts on release), 178 (game menu), 290 |
| `switch-homebrew-no-loader`, `switch-direct-launch-heap`, `switch-eager-guest-views`, `switch-protect-process-memory`, `switch-report-guest-mapping-failure` | Horizon start-up, heap and guest memory | the base's Horizon layer (masseffect-nx / nfsmw-nx), ports 58 (memory governor), 270-271 |
| `switch-passive-profile-io`, `switch-sample-main-thread`, `switch-publish-title-timing`, `switch-trace-presentation-stalls`, `switch-trace-audio-playback`, `switch-opt-in-audio-callback-timing` | profiler and diagnostics | ports 83, 153, 167, 230, 236 (the base's profiler, stall dumps, audout counters) |
| `check-xex-image-ranges`, `report-ppc-debug-trap-address` | dispatcher range check, trap addresses | ports 167, 219 (indirect census, guest callers in dumps); to check |
| `libmspack-real-source`, `isolate-desktop-sdk-output` | build fixes of the original's SDK copy | the base's own build (port 190, REXGLUE_OUTPUT_IN_BUILD) |
| `trace-fifa-archive-reads` (diagnostic) | read tracing | ports 146 (4 MB reads), the base's I/O counters |
| The original's desktop baseline (Linux, Vulkan, llvmpipe) | | the base's PC build on Windows (D3D12, or Renut on Vulkan) |
| tools/Stage-Game.ps1, Stage-SD.ps1, Generate-Game.ps1, Prepare-Dependencies.ps1 | staging and generation scripts for the original layout | the base's codegen.ps1, post_codegen.py, build scripts; staging of the package in step 10 |

## c. General work the base has in no form

| Original | Plan |
|---|---|
| `fifa-host-codegen` (generator: branch classification by the function's own base, conditional branches to another function as tail calls, shared tail labels, unresolved-target fatal) | grafted only if the base's generator fails on FIFA's modules without it (step 3 decides; handoff if so) |
| `fifa-function-tables` (dispatch tables of default.xex and FootballCompEngzf relocated so they do not run into fifadllzf's image at 0x82300000) | **Needed**: the base's Memory::InitializeFunctionTable puts every table at its image end, and default.xex's (0x821C0000, about 2.3 MB) reaches fifadllzf's image at 0x82300000, so the game module cannot load. Grafted in a general form: the generator moves only a table that would run into another module's image, to after every image and kept table (64 KB aligned), and writes the address into that module's pch (`REX_FUNCTION_TABLE_BASE`, so the fast lookup stays) and its `PPCImageInfo::function_table_base` (the runtime allocates it there; the dispatcher checks images and tables as separate ranges). A project whose tables fit generates byte-identical code. Handoff for the base (step 11). |
| Switch linking of a game's other modules (the original SDK's `rexglue_switch_link_module`: ld -r, objcopy --localize-hidden, the two entry points renamed per module, a registration source) | **Needed**: the base has only the registry half (port 334: `RexSwitchRegisterStaticModule`; its own row says a second module "also needs codegen template work"); the template made every module a SHARED library. Grafted: `REXGLUE_MODULE_LIBRARY_TYPE` (SHARED on the PC, STATIC on the Switch) in dll_targets_cmake.inja and the link function in sdk/cmake/rexglue_switch.cmake, registering through the base's registry. Consequence: Renut's Direct3D hooks for fifadllzf must be compiled into that module's target. Handoff for the base. |
| The FIFA picture facts the deko patches fixed (below) | each checked on Renut; a Renut fix any game could hit becomes a handoff (step 11) |

### FIFA picture facts from the original's renderer work (to check on Renut, step 5)

1. 3D textures fetched as 2D in the menus (ReStreet's finding): slice zero.
2. The court lighting: a 512x512 RGBA8 resolve the game reads back on the CPU (`13F5D000` / `12F5D000`); 256x256 squad
   portraits read back the same way. Renut must leave these resolves in guest memory for the CPU to read.
3. A writable 512x256 linear R8 text atlas the UI draws from while the CPU rewrites it.
4. Cube coordinates, packed volume bases, volume slice uploads.
5. Texture fetches with invalid tags that FIFA uses anyway (`deko_allow_invalid_texture_fetch`).
6. The 768-byte shared constant block (texture sign modes at byte 512).
7. Open in the original: the purple tint on the pause scene, the oversized portrait behind the Event Map, magenta
   spectators on the desktop, transiently malformed glyphs.

## The base's Katamari layer: removed

app/src/katamari_keys.cpp and its hooks, app/config's Katamari tables (renut_funcs.toml, renut_hooks.toml,
renut_crt.toml, overrides.toml, hot lists, lr / r1 choice files), app/src/cpu/hot's Katamari lists and natives,
app/indirect_promotions.txt, pgo/ and pgo-inplace/, app/katamari_switch*.toml, tools/make_katamari_tomls.py,
dist/switch/katamari-nx, its DLC pack list, its shader file records (tools/katamari_files.py stays as a model for
FIFA's shader finder), the Katamari forwarder ID in the tomls.

## The player's keys: see docs/street12-ultimate-notes.md

## Order of work and status

| Step | Status |
|---|---|
| 1. Inventory | this page (first version 2026-11-28) |
| 2. Modules and the generated tree | done: three modules generated, post-processed per module, linked (PC) |
| 3. Code generation and the PC port | done: the emulated GPU and Renut (D3D12) play the front end and five-a-side, the crowd right (DXC v1.8.2407, the base's) |
| 4. Calling-convention censuses | done: default.xex and FootballCompEngzf none / 0; fifadllzf v32-v40 of sub_83BACB18 listed (port 224), exit reads value-independent |
| 5. Switch build, Ryujinx | done: Renut bound to XDK 2.0.20764 (docs/street12-renut.md); the NRO plays five-a-side in Ryujinx at ~55 fps; open: the crowd on deko3d (black silhouettes) |
| 6. Not-exact censuses | done for the shipped forms: PC censuses of three scenes (emulated GPU) and the step 6 a run under Renut (census_renut: snapshot verify 0 of 482,000, delta layout guard retired, stack forwards and r1 mirror 0 differences); not run: the guard races, the poison race, the stale-read / memo census build, SSASR_CALL_RELOADS (each a build of its own; every form they gate stays off) |
| 7. Hot functions | Ryujinx proxy list (app/config/hot_functions_street12_ryujinx.txt), all in fifadllzf; the machine copies need a module form first (they hook functions of the executable only) |
| 8. Media | measured (docs/street12-ultimate-notes.md); no stand-in kind of the base fits FIFA's containers |
| 9. PGO + LTO preparation | tree ready: Katamari's profile removed, PGO reaches the modules; LTO stays off for them (ld -r) |
| 10. Console package | built: out/packages/2026-11-28_2012_rebase1 (own test folder, release layout, ELF, source, notes, DKSH cache of 856 variants); not installed (no console access) |
| 11. Handoffs | out/handoff: 7 patches and notes |

## Decisions needed from the user

- (Decided 2026-11-28: the user authorised it; v1.8.2407, the base's version, is in use.) **The DirectX Shader Compiler release (Microsoft) for Renut.** Renut's shader translator and host shaders need DXC
  with SPIR-V output in app/thirdparty/reblue-XenosRecomp/thirdparty/dxc-bin (bin/x64, lib/x64; the base does not
  commit these binaries). None on this PC has SPIR-V output, and the rules forbid downloads without the user's word.
  Without it: no Renut on the PC (its census lines: the delta layout guard, the snapshot verify, the N18 census) and
  no Switch shader package (tools/switch_shaders.ps1), so no Switch build that draws. (SPIRV-Cross, the chain's other
  external source, is on this PC: the original project's .deps/sdk-nx/thirdparty/SPIRV-Cross, usable read-only.)
- The commit identity (a placeholder noreply address until the user gives theirs).
- Relaxed floats (SSASR_RELAXED_FLOATS): FIFA's census finds more than one ulp in about 14 % of the operations it
  changes (docs/street12-near-exact.md). It changes the picture: off unless the user decides otherwise.
- The console session (the test package's ABBA, the in-run A/B, a profile, PGO): only with the user's word; nothing has
  been installed or run on the Switch.

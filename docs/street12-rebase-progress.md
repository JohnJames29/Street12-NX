# Street12-NX rebase: progress log

Newest last. Each line: date, what was done, its evidence. The plan and inventory are docs/ultimate-rebase-plan.md;
the game's notes (keys, modules, fixes) docs/street12-ultimate-notes.md; the not-exact census table
docs/street12-near-exact.md.

## 2026-11-28

- Upstream checked: `git ls-remote` of renut_nx_ultimate_base gave `b724b9f` (Ports 392-393), the revision the
  assignment named. Cloned read-only to `C:\github\renut_nx_ultimate_base`.
- Read: rebasing-a-port-prompt.md and porting-a-360-game-prompt.md in full, the README, docs/README.md, building.md,
  changelog.md (ports 44-393), xdk-notes.md, off-by-default.md sections 1-3a (the rest, and ultimate-fixes.md row by
  row, as each step reaches them: ultimate-fixes.md is 504 KB).
- Environment resolved (docs/ultimate-rebase-plan.md, "Inputs"): XDK 2.0.20764 by tools/xex_info.py on all three
  modules; default.xex is the launcher, fifadllzf.xex.dll the game with its own D3D9; no RenderDoc and no installer
  template on this PC.
- Worktree `C:\github\STREET12-NX-ultimate`, branch `ultimate` (from `main` at `bf1ef9f`). First commit `e60a5152`:
  the base's tree, all 24,348 blobs identical to the base's (`git ls-files -s` compared; the PC's `core.autocrlf =
  true` had changed 16,398 of them on a first try, so this worktree sets it false in its own config).
- Toolchain without downloads (docs/ultimate-rebase-plan.md, "This PC's toolchain"): clang 23.1.1 (llvm-mingw, read-only)
  on VS 2022's MSVC 14.44; an xxhash stand-in built from sdk/thirdparty/xxHash in out\venv. The host generator
  (`sdk\out\win-amd64\rexglue.exe`, 790 steps) built clean. Commit `1a88d7e4`: the scripts read this PC's folders from
  `out\pc_env_local.bat`.
- Game files: `out\game_root` is a real folder of hard links to `.work\disc`'s 18 top-level files and the DLC module,
  with junctions for `data\` and `nxeart\`; `app\assets` is a junction to it. Nothing copied. (A first codegen through a
  junction straight to `.work\disc` wrote the VFS index into the original's `.work\cache`, which it created; that file
  and folder were removed again, and the worktree's own root keeps the index in `out\cache`.)
- First codegen: the base's generator refused a DLC junction that resolves outside the game root (the DLC module is a
  hard link now), and warned "not in any code region" for 54,105 functions of fifadllzf: 53,564 of the Android
  config's entries are 4-byte "functions" over a zero padding word (the word at each is 0 in the loaded image, which
  is byte-identical to the original project's own dump). Those separators are left out of
  app/config/fifadllzf_funcs.toml; its 3,591 entries that name code are kept.
- Katamari layer removed (commit `cee897bc`) and FIFA's game layer grafted (commit `fb1073e4`): GameData/ beside the
  NRO, street12-nx.toml, World Tour's DLC module alias, the NRO build ID line; the USB camera stubs are left behind
  (the base's xboxkrnl_usbcam.cpp returns the same values).
- Code generation, three trials on fifadllzf: (1) the Android port's whole config without its zero-word separators
  left 688 branches as REX_FATAL ("Unresolved b target", jump-table cases and shared accessor tails split into
  functions); (2) .pdata alone stopped on 12 "target not in any function" tail branches; (3) .pdata plus the Android
  file's 17 hand-written entries (exactly those 12 targets and five more). The third is the config.
- The generator's quadratic "notify every function" was measured: fifadllzf's GapFill took 37 s with the Android
  config, several minutes with .pdata alone; the original's fix for it is output-identical but not needed (left
  behind; a handoff candidate).
- Two pieces of general work the base lacks, both required by a three-module game, grafted in source (built and
  checked below): the dispatch-table relocation (default.xex's table at its image end would reach fifadllzf's image;
  the generator now puts it at 0x88190000 and passes the address to the pch and PPCImageInfo) and the Switch linking
  of other modules (ld -r, objcopy --localize-hidden, per-module entry names, the base's static module registry).
- tools/post_codegen.py: a module with its own image dump and XEX gets every exact step on its own folder (scratch run)
  instead of store cards only (STREET12_MODULE_PASSES=0 for the old behaviour).
- Codegen final (commit `4b633f57`): 108,396 functions in three modules, 0 unresolved branches, 0 REX_FATAL sites;
  post_codegen in full on all three (fifadllzf and FootballCompEngzf through the per-module path). hook_collisions:
  0 of the app's 468 address hooks at a FIFA function start in any module.
- PC build (RENUT=OFF, the SDK's emulated GPU): first try stopped on the missing host glslangValidator
  (tools/build_glslang.bat built it); the second build relinked the generator, so it re-runs codegen and post_codegen
  by itself before compiling (in progress at the end of this session: out/build_pc.log).
- RYU_NEW made: out/ryu-ult (Config.json, bis, system, profiles from RYU_FROM; GameData a junction to out/game_root).
- Renut: state tables found and checked (222 state hooks mapped, out/street12_state_hooks.json, not applied); 11
  non-state signature leads; the D3D library keeps Katamari's order inside an object file, but object files are
  ordered differently (tools/street12_d3d_align.py: a first order alignment, reliable only inside anchored regions).

## Next (when resumed)

1. Finish the PC build; first boot with `tools/run_pc.ps1 -Extra "--gpu_plugin=xenos"`; fix what stops it; PC verify;
   built_ptr_scan.py on all three trees.
2. Step 4: cc_entry_census.py / cc_exit_census.py with --gen on each module (the main tree: entry census "none", exit
   census 0 reads, already).
3. Build the Switch NRO (tests the uncommitted-until-now module link graft), then Renut: apply the state map, place
   the ~94 other hooks (per-object-file order alignment, leads, argument registers), fix d3d.h's device layout for
   2.0.20764, compile the hooks into fifadllzf's target; decide the launcher's D3D.
4. The register-diet audits and a codegen with them; step 6 census runs; steps 7-11.

## 2026-11-28 (continued)

- PC build fixes: the modules' self-checks and censuses bridged to the executable (commit `70396fa3`); the base's PC
  build without Renut (its build_pc.bat default) did not link (display_sync / frame_stats live in Renut's library),
  fixed with no-op answers when Renut is off.
- **Blocker for Renut (PC and Switch): no DirectX Shader Compiler with SPIR-V output on this PC.** XenosRecomp and
  Renut's host shaders need DXC's release binaries in app/thirdparty/reblue-XenosRecomp/thirdparty/dxc-bin/bin (the
  base does not commit them; its NOTICE.md names Microsoft's release). The Windows SDK's DXC (copied there, not
  committed: dxc.exe, dxcompiler.dll, dxil.dll, dxcompiler.lib) builds XenosRecomp but has no SPIR-V code generation;
  every other dxcompiler.dll on C: and D: (browsers, launchers) was tested and has none either. The PC build therefore
  runs without Renut (banjo_renderer = "emulated", the SDK's emulated GPU) until the user allows fetching the DXC release.
- First PC boot (out/pc_runs/boot1): the launcher loaded fifadllzf, its threads started and it opened data0.big and
  locale.big, then stopped at an unregistered vtable thunk 0x82611FC0. 315 pointer-reached functions declared in
  fifadllzf and 34 in the launcher (commit `2bafd041`); rebuilding.
- Third PC boot (out/pc_runs/boot3, emulated GPU, 180 s): no stop. The launcher hands over to fifadllzf, the EA intro
  and the attract sequence play: the London European Championship venue, players, ball, crowd and floodlights drawn
  with correct colours (the original's desktop build drew dark kits and magenta spectators). FIFA's type 22 debug
  traps log and continue, as in the original.
- The PC build reaches gameplay: the whole front end (legal, EA logo, title, autosave notice, main menu), five-a-side
  (Chicago Fire at the adidas indoor venue, goals, the Instant Replay tool), Practice Arena and World Tour (the copied
  career: Event Map, Carlisle 4's at the Gym, live play; the Gym's court needs readback_resolve = full on the emulated
  GPU, the original's court-lighting fact) - all on the emulated GPU, input by input_script.
- Census runs (docs/street12-near-exact.md): five-a-side 480 s, Practice Arena 400 s, World Tour 420 s. Every exact
  form's check 0 differences. CG-13's sites named and judged harmless: kept on. Near-exact #1 / #17 / #5 are 0; #2,
  #41, #42, the float copies' flush and relaxed floats count. 384-395 indirect sites promoted in fifadllzf.
- PC tooling fixes on the way: the emulated GPU's 10 s census reports (none ran before), the module DLLs' debug
  info and site naming, cg13_census -UserData, a log flood from FIFA's type 22 debug traps (about 200 a second;
  census runs use log_max_file_size_mb = 400).
- Step 4 on fifadllzf: entry census names sub_83BACB18 (v32-v40 read on entry): listed in
  app/config/scratch_vectors_read_on_entry.txt. Exit census: 50 of 79,422 indirect sites; tools/cc_exit_reads.py showed
  most came from two wrong pointer-function entries of mine (0x834EC25C, 0x83578798, now left out); the rest (r0 at
  49 sites) to be classified on the regenerated tree (the base's known case: r0 read by FIFA's `twi 31,r0,22` debug
  traps, value-independent).
- Handoff patches 01-07 for the base in out/handoff (all apply to b724b9f).
- Indirect promotions: a list per module (indirect_calls.py refuses sites not in the tree it is applied to); 395 sites
  of fifadllzf promoted, 66 with two or three targets; checked in five-a-side: 215,272,465 promoted calls, 0
  differences.
- Step 4 closed: fifadllzf's exit reads are FIFA's `twi 31,r0,22` traps and vslo128 destinations (no real read). No
  setjmp / longjmp in any tree.
- Step 9: PGO reaches the module targets; LTO not for them (ld -r and objcopy need code). Katamari's profile is gone.
- Step 10: package script, tomls (shipped with logs, play, A/B with control target 1, isolated), README, console notes
  (docs/street12-console-test.md), credits in THIRD_PARTY_NOTICES.md. The NRO waits for the Switch build.
- Confirmed again: no DXC with SPIR-V output on this PC (every dxc.exe found answers "SPIR-V CodeGen not available").

Next (after the DXC decision): RENUT=ON PC build, Renut's hooks bound to FIFA's XDK 2.0.20764 D3D (the 222 mapped
state hooks applied, the ~94 others from the leads, d3d.h's device layout checked by the delta layout guard), the
Switch build with the module linking (handoff 02's test), Ryujinx to gameplay, the Renut census lines, then step 7 from
a Ryujinx or console profile and the package.

## 2026-11-28 (second session: the user authorised DXC and the missing tools; no console)

- DXC v1.9.2609 (Microsoft's release, SHA-256 and Authenticode checked) in the git-ignored dxc-bin folder; RenderDoc
  1.47 (renderdoc.org, signed) in out/downloads; devkitPro's switch-libopus (dkp-pacman); SPIRV-Cross and uam built
  into out/deko3d_tools.
- Renut bound to FIFA's Direct3D (docs/street12-renut.md): 324 hooks plus the occlusion batch hook, the device layout
  rewritten, the module bridge. The PC build with Renut plays the menus and a five-a-side match; the crowd's colours
  are the open picture difference.
- The Switch shader package made (379 shaders, all compiled by uam); the Switch build started.
- DXC: v1.8.2407 (the base's: its headers identical) in place of v1.9.2609, which drew the crowd in one colour per
  spectator on the PC and made a host geometry shader too large for the Switch GPU.
- The Switch build links (all three modules; handoff 02 tested): app/out/switch/renut.nro, 143 MB. In Ryujinx (the
  original project's emulator build, this worktree's data folder, no firmware: the menu's shared fonts off by a new
  key) it boots, runs the front end at 60 fps and plays a five-a-side match at about 55 fps, no draw dropped. Open there:
  the crowd draws as black silhouettes (the PC draws it right): the deko3d shader path, being bisected.

- The deko3d crowd, bisected (Ryujinx runs ryu4 to ryu13, two RenderDoc runs): each spectator one flat colour that
  changes from run to run; not the passes alone, the atlases, the UVs, the constants, pushed constants, the fetch cache
  or precision. The fault: the per-spectator record of the crowd shader's fifth fetch (by address, g_DkAddressWindow)
  is the wrong one and the same for every draw. Open for the console (docs/street12-renut.md has the evidence and the
  next test). tools/run_ryujinx_rdc.ps1 ported; tools/rdc_vsout_range.py new.
- The console package: out/packages/2026-11-28_2012_rebase1 (test folder street12-nx-ultimate, release layout, ELF,
  source of 68d69982, notes, a DKSH cache of 856 variants from the Ryujinx pipeline list). Not installed.
- Hot functions: the Ryujinx profile's list (app/config/hot_functions_street12_ryujinx.txt), all in fifadllzf; the
  machine copies hook only the executable's functions, so a module form comes first (and the console's profile).
- The step 6 a census under Renut (docs/street12-near-exact.md, census_renut): every check clean.
- Handoff patches 08-10 split out (out/handoff).
- Seen once in 13 Ryujinx runs: a stall on the white screen before PRESS START.

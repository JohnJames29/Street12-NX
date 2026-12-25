# street12-nx on the ultimate base: what to test on the console

The package's PACKAGE_NOTES.txt (tools/package_switch.ps1 -Notes docs/street12-console-test.md). Nothing here has run on
the console yet: every step below is for your session, when you authorise it.

## Before the first start

- Install only COPY_TO_SD_test (sdmc:/switch/street12-nx-ultimate/). It reads the game files of your install,
  /switch/street12-nx/GameData, and writes nothing there; profiles, the shader cache and logs stay in its own folder.
  Start it from the Homebrew Menu (a launcher that gives the NRO no path makes it fall back to /switch/street12-nx/).
- The first start compiles shaders into its own cache/ (slower menus at first; later starts reuse it).

## The test (the last release against the rebased build, ABBA)

Same scenes, same docked or handheld mode, the same order for both builds: A = the last release
(/switch/street12-nx/street12-nx.nro), B = the rebased build (the test folder). Run A, B, B, A, each for the same scenes:

1. Boot to the main menu (legal screens, EA logo, the title, the autosave notice).
2. Five-a-side: one match, Chicago Fire at the adidas indoor venue (the PC census scene), with a goal and the Instant
   Replay tool from the pause menu.
3. Practice Arena: dribbling and shots for two minutes.
4. World Tour: your career's next event (the Gym's court lighting: the earlier build's readback fact).

Look for: the picture against the last release (lighting, the court, players, crowd, menus with 3D textures), sound
in every channel, input, any stall. A game that slows down runs per frame: compare scenes by frame, not by time.
Send back the test folder's logs/ and logs/rex/ after each B run (street12-nx.toml has the logs on;
street12-nx_play.toml has them off).

## The in-run A/B

Copy configs/street12-nx_ab.toml over street12-nx.toml (it keeps the test folder's game_data_root line) and play one
scene for at least 4 minutes per listed target (each target 30 s on, 30 s off, in turn). The 10 s report lines
"[renut A/B]" in logs/rex/ give each target's halves; target 1 is the control (does nothing on deko3d).

## A profile

The test toml has the SDK's stack sampler on (switch_profile_stacks = true: logs/rex/rex_profile.log). The package's
street12-nx.elf maps its addresses to source lines (tools/switch-cpu-profile.py, tools/switch_hot_symbols.py and the base's optimising-functions.md),
and source_<commit>.tgz is the source of that NRO. It feeds step 7 (the hot functions of fifadllzf to machine-optimise).

## PGO (after the first test, docs/building.md section 4)

The base's profile was Beautiful Katamari's and is gone (pgo/README.md). FIFA's is made from this tree:
1. An instrumented NRO: `-DBANJO_PGO=generate -DBANJO_SWITCH_LTO=ON` (the game's modules get the instrumentation too:
   app/CMakeLists.txt). Play the scenes above; it writes pgo/banjo_pgo_<N>.stream next to the NRO.
2. Merge on this PC: `python tools/pgo_merge.py <streams folder> pgo-inplace`.
3. The optimised NRO: tools\build_switch_release.bat, then the same ABBA against the non-PGO build.

## Not on in this build (your decisions, docs/street12-near-exact.md)

Relaxed floats (more than one ulp in 14 % of the operations it changes), near-exact #2 / #41 / #42 and the float copies'
flush (they count in FIFA's scenes). CG-13 (one flush mode) is on, its sites judged harmless.

## Known before the console session (PC and Ryujinx, 2026-11-28)

- The crowd's spectators draw each in one flat colour on the Switch build in Ryujinx (black, green or purple, changing
  from run to run); the PC build draws them right (docs/street12-renut.md, "The Switch build in Ryujinx"). Look at the
  stands first, in a match and in the instant replay: if the console draws them right, the fault is Ryujinx's. If not,
  run once with banjo_renut_diag_stream_dump_vs = "497EB3E49500EA95" in the toml and send logs/ back.
- Once in 13 Ryujinx runs the game stayed on the white screen before PRESS START. Note it if it happens.
- The test package's DKSH cache (deko3d_shaders.bin, 856 variants) comes from the Ryujinx runs' pipeline list: the
  console compiles what else it needs at the first sight of each, then keeps it.
- The menu's font in the test folder's toml is the console's own (menu_shared_fonts stays on; it was off only for
  Ryujinx, which has no system archives here).

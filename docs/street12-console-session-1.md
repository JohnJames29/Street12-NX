# Console session 1 (2026-11-28/29): the rebased build on the Switch OLED

Stock clocks: FIFA Street's sys-clk section (05E18FC95BE7C000: CPU 1785, GPU 921, memory 1600 MHz) removed for the
session; the original file is kept byte for byte on the PC (out/console/sysclk_config_original.ini, SHA-256
f08652ae...51ef) and on the SD (/config/sys-clk/config.ini.street12-backup). No other title's section changed. Docked,
1920x1080 output, 720p render, the console charging.

Install: /switch/street12-nx-ultimate/ (NRO, toml, DKSH cache of 856 variants, configs/), every file SHA-256 checked after
the upload. Game data read from the release's /switch/street12-nx/GameData (mounted read-only by both builds). The
release's folder, saves and forwarder untouched: its settings save, header and achievements file hash the same after its
run as before (backup on the PC: out/console/release_saves_backup). The rebased build keeps its saves under its own
folder (/switch/street12-nx-ultimate/renut/, its app name), seeded with a copy of the release's settings save.

## Found and fixed on the console

- The test folder's build stopped at "--game_data_root was not provided": the SDK reads the key before it loads the toml
  beside the NRO, so the toml's game_data_root never counted on the Switch. Fixed in src/renut_app.h (commit 253d9032);
  the NRO on the SD is that build (SHA-256 56247634...3705, link map in out/console/build_253d9032).
- Controls: the rebased toml has input_xbox_layout = true (buttons by position: the Pro Controller's bottom button is
  Xbox A); the release maps by letter. Not a fault; a tester presses B where the release takes A.
- The first "stuck at PRESS START / autosave notice" was that mapping (and presses during loading), not a hang.

## The spectator defect on hardware

- The rebased build draws the crowd on the console as the PC build does: the near rows with their clothes, skin and
  hair, the far rows tinted per spectator as in the PC Renut capture. The Ryujinx defect (each spectator one flat colour
  changing from run to run) does not happen on the console: it is Ryujinx's.
- The release (Codex's last build) draws the same stands as black silhouettes on the console (the match view and the
  instant replay's side stand).

## A1: the release (Street12-NX, build ID 866DEB8B...), stock clocks

Boot to the main menu, five-a-side (Chicago Fire against Chicago Fire, adidas Z5, night) with a goal and the pause
menu's Instant Replay, then Practice Arena (out/console/A1/release.log, series.csv; tools/console_perf_series.py):

- menus 60 fps (GPU 2.2-2.9 ms); loading screens 30 fps.
- five-a-side: 55-58 fps in open play (GPU 10.4-11.0 ms a frame, ~500 draws a frame); dips to 30 fps for 10-30 s
  windows around goals and camera cuts (GPU 17-21 ms, 600-1000 draws); the replay tool 29.5-30 fps (GPU 13.6-21 ms,
  ~1000 draws).
- Practice Arena: 59.5-59.9 fps (GPU 8.8-9.1 ms, ~140 draws).

## B1: the rebased build as packaged (1080p render docked, SMAA), stock clocks

out/console/B1 (renut_B1.log, series.csv, rex_profile.log). Same route as A1.
- menus 59-60 fps; Practice Arena 59.1 fps (GPU 15.8 ms: the 1080p render).
- five-a-side open play 45-50 fps, GPU 19-21 ms a frame, render thread 6-8 ms: GPU-bound at 1080p with SMAA. Goals and
  cuts 24-35 fps (GPU 25-31 ms). Frame pacing: 1 % lows 25-45 fps in play.
- Not a like-for-like comparison with the release, which renders 720p without SMAA: hence B2 at the release's settings.

## B2: the rebased build at the release's work (720p render and output, no SMAA), stock clocks

The test toml with banjo_renut_render_height_docked = 720, banjo_renut_display_height_docked = 720, banjo_renut_smaa =
false (out/console/toml_matched.toml; put back to the package's toml after the session). out/console/B2.
- five-a-side open play: 60.0 fps locked (17 of 20 windows 59.9-60.1), GPU 9.0-9.9 ms, render thread 5.4-6.3 ms; 1 %
  lows 31-41 fps, 99th percentile frame 26-36 ms. Goal / camera-cut windows 24-58 fps (GPU 10-16 ms).
- menus 60 fps, GPU 5.2 ms.

## A2: the release again, stock clocks (closes ABBA)

out/console/A2. five-a-side open play 52.7-56.6 fps, GPU 11.3-12.3 ms (~540 draws a frame): A1 and A2 agree (55-58 and
53-56), so the order did not bias the comparison.

## The baseline (five-a-side open play, docked, stock clocks, same match and route)

| Build | Render | FPS (10 s windows) | GPU ms a frame | Render thread ms | Simulation speed (match clock / wall clock) |
|---|---|---|---|---|---|
| Release (A1, A2) | 720p, no SMAA | 53-58 | 10.4-12.3 | (not logged) | 0.37x |
| Rebased (B2) | 720p, no SMAA | 60.0 | 9.0-9.9 | 5.4-6.3 | 1.00x |
| Rebased as packaged (B1) | 1080p, SMAA | 45-50 | 19-21 | 6-8 | (not measured) |

## Simulation speed (the user's question: is the rebased build too fast?)

Measured independently of any FPS counter: the match clock on screen (the game's own countdown, "Timed match" 3:00 and
World Tour's "two halves of 2 minutes", real seconds on the Xbox 360) read from screenshots, each followed at once by
the console's wall clock (get_datetime, under 1 s later; error about 2 s per reading).
- Rebased, B2: 2:59 at 00:36:51, 2:35 at 00:37:16, 2:04 at 00:37:47, 1:18 at 00:38:32: 101 game seconds in 101 wall
  seconds, 1.00x, no stoppage in between. World Tour (1:55 to 1:20 by 03:59:25, about 30-35 s after the first reading)
  agrees roughly; B1's readings were not kept.
- Release, A2: 2:58 at 04:02:35, 2:48 at 04:02:58, 2:33 at 04:03:40, 2:31 at 04:03:45, 2:16 at 04:04:30: 42 game seconds
  in 115 wall seconds, 0.37x, while its own log reports 53-56 swaps a second and 60 vblanks a second.
- So the rebased build is not too fast: it runs at the Xbox 360's speed. The release plays at about 37 % of real speed
  (its game frames are presented but the game advances less per second than the 360 does): what the user saw as the
  rebased build "running fast" is the release's slow motion gone. In the code: the guest timebase is 50 MHz
  (sdk/src/system/runtime.cpp) and the time scalar 1.0 (nothing sets it), as the Xbox 360's.
- Not measured here: the release's cause (its source is the original project's; a separate investigation).

## World Tour (rebased build; the PC's career save copied into the test folder)

The Event Map, Carlisle 4's, the Gym loaded and the match plays at 60 fps (GPU 7 ms). Picture fault: the Gym's court,
walls and surroundings draw black; only the players, ball, nets and the HUD show (the PC needed readback_resolve = full
for the court lighting: the console path lacks that, or the Gym's lit surfaces fail on deko3d). Open: the next item.
The release was not run in World Tour: its folder has no career, and starting one would write to its saves.

## The crowd

On hardware the rebased build draws the spectators right (clothes, skin, hair; a per-spectator tint in the far rows),
in the match and the replays. The release draws the same stands as black silhouettes (A1, A2). The Ryujinx defect is
Ryujinx's.

## Profiles

- Hot functions: app/config/hot_functions_street12_console.txt (B1: 24,378 busy samples, 25 threads; Job Manager 34 %,
  RenderThread 23 %, Main XThread 16 %). Top: sub_8327DD30 4.1 %, sub_8326E0A0 3.8 %, sub_82AA60E8 2.8 %, then the
  renderer's FastDrawLocked 1.9 %; every hot guest function is in fifadllzf (the machine copies need a module form).
- PGO: not collected. It needs an instrumented NRO (BANJO_PGO=generate) built and uploaded, then a play session; not
  started in this session.

## Housekeeping

sys-clk's original file back (SHA-256 f08652ae...51ef matched on the SD), the backup copy removed; the test toml back to
the package's (d165d778...a6d1); the release's saves and GameData unchanged (hashes; GameData sizes and dates as the
snapshot). One idle B2 session left running for 3 h wrote 20 rotated logs (100 MB); the 18 not needed were deleted.

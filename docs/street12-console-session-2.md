# Console session 2 (2026-11-29): the migration, the user's defects, the crowd's real cause

## The user's runs (handheld, the test folder, before this session)

out/console/U1 (renut_006-008.log from /switch/street12-nx-ultimate/logs). renut_007/008 are the user's: handheld,
1280x720, 720p render (handheld always), SMAA not drawn (0 frames: handheld). Five-a-side 46-50 fps for minutes in 007
(GPU 12-13 ms, render thread 9-10 ms), 60 fps for most of 008 (GPU 9.8 ms, render thread 5.5-6 ms); 1 % lows about
30 fps even at 60 (a frame of two refreshes about once in a hundred); 600 "SLOW" SD reads of data*.big (median 10 ms,
90th percentile 17 ms, longest 378 ms). The [xma] lines show decoding running; no underrun counter is logged.

## Phase 1: the migration (done, but the console hung on the first start: see below)

- Backups on the PC (out/console/rollback/): release_codex/ (the release's NRO fe57a3b6..., toml, icon, saves and
  achievements, sha256.json; saves identical to the first session's backup), ultimate_test/ (the test folder's saves:
  the World Tour career copy the user played on, its toml), rebased_b7f8b90d/ (the first migrated NRO and its ELF).
- Code (commit 1417d242): profiles and saves in <NRO folder>/street12-nx/ (the release's), not renut/; the toml's
  user_data_root and cache_root count; docked 720p render and output and SMAA off by default, 1080p and SMAA as options
  in the player's toml; tools/street12_deploy.py (backup, deploy with SHA-256 checks before replacing, put/get/hash).
- Installed in /switch/street12-nx/: street12-nx.nro (b7f8b90d...), the test-session toml (logs on), the test folder's
  grown DKSH cache (890d1800..., 1,041 variants), its index and pipeline list. GameData untouched.
- sys-clk: the console's /config/sys-clk/config.ini was already without FIFA's section (SHA-256 2e315dbf..., the
  stock version made in session 1): the user's handheld runs were at stock clocks. The original with FIFA's section is
  on the PC (out/console/sysclk_config_original.ini, f08652ae...) and now also on the SD
  (/config/sys-clk/config.ini.street12-oc-backup, SHA-256 checked). The HOME Menu's own section (0100000000001000)
  overclocks qlaunch only; no game is affected.
- The HOME Menu forwarder started the rebased NRO at stock docked clocks (overlay: CPU 1020, GPU 768, RAM 1600).
- Then the console stopped answering (sys-autopilot, then ping) within 15 s of the start. Cause, reproduced in
  Ryujinx (ryu14: closed 26 s in; ryu15 with street12_clock_log = false: ran 9 minutes): the new [clocks] logger ran on
  a std::thread, and a pthread created from the SDK's thread hangs the process on Horizon (masseffect_deferred_recording.cpp
  had met it). Fixed: a libnx thread (8c86544f build; ryu16 ran 9 minutes with it). The installed NRO still has the
  bug: the console needs a power cycle, then the fixed NRO before FIFA is started again.

## The crowd (open; the cause narrowed to the game's own data)

Ryujinx experiments (out/emu_runs/ryu14..ryu21, the five-a-side input script):
- Not the generic shader variants: with banjo_deko3d_async_variants and async_cache_reads off (0 stages generic) the
  crowd is still flat (ryu15). The correlation (user's runs 55-63 generic stages, mine 1-2, Ryujinx 145-187) was not
  the cause.
- Not the renderer's draw caches: whole buffers, kick reuse, mesh and geometry objects, fast draws, fetch cache and
  snapshot deltas all off: still flat (ryu16).
- The fetch dump (ryu18; the diagnostic in draw.cpp) and a RenderDoc capture (ryu19, tools/rdc_fetchwin.py): the
  crowd's fifth bound fetch is stream 1 of the declaration, a 12-byte record per spectator (two words of half floats,
  then a UBYTE4 word: the tint index in its first byte, the spectator's RGB tint in the other three). The renderer
  copies the records as the guest holds them and the GPU reads them at the right slots.
- rr6_frames_ahead = 0 (the game waits for the render thread at each Swap) turns the whole crowd black (ryu20).
- A watch of one record's tint word (ryu21: a thread polling it every 100 us, the game's Swaps, the render thread's
  copies): 20 00 00 00 from the start of the match to the end of the watch. The game never wrote that spectator's
  colour bytes: index 0x20, RGB 0, and a zero tint is a black silhouette (pixel = texture x tint). Spectators whose
  records had colour bytes (A9A9A9, 877646, 7F077F in ryu18) draw coloured.
So the renderer draws what the game wrote; on the Switch and in Ryujinx the game leaves most spectators' colours unset
(the release does too: its black stands), on the PC and in session 1's docked console runs it set them. A game-side
condition (a job that does not get to run, a time budget, a load that has not finished) decides it. Next: find the guest
code that writes the colour bytes (the PC build, where they are written) and what gates it.

## The overclock FIFA needs (the user's request, 2026-11-29 23:30; docked, five-a-side)

Measured in one match (out/console/OC1): a temporary sys-clk section for the running title (Dead Cells'
0100646009FBE000: the Homebrew Menu's title override; it had no section) raised only the CPU every 60 s, the real clocks
read by the SDK profiler (rex_profile.log "clocks:"), then the stock config put back (SHA-256 2e315dbf... matched).
- CPU 1020 (stock): 46-57 fps in open play (the game thread is the limit: it never waits for the renderer).
- CPU 1224: 57-60 fps.
- CPU 1428: 59.9-60.1 fps for the whole minute (GPU 9 ms, render thread 5.9 ms, GPU and memory at stock 768 / 1600).
- CPU 1581 / 1785: 60 fps with more room at goals and replays; 1785 gave the best 1 % lows (53-55 fps in a 650-draw
  scene). SoC 42-45 C throughout.
So docked needs CPU 1428 MHz for a steady 60 (no GPU or memory overclock); handheld not measured (the GPU, 12-13 ms a
frame at 460.8 MHz in the user's runs, would want a step too). The user's original FIFA profile (1785 / 921 / 1600) is
kept at /config/sys-clk/config.ini.street12-oc-backup.

## Later the same night: the crowd fixed, the release clock, the DLL copies, audio

- The crowd (commit acc294e0): FIFA reads back on the CPU a downsampled render (a k_8_8_8_8 chain, 1024x1024 to 4x4,
  resolved and locked at match load and during the match) and weights it by alpha into each spectator's tint (the
  record's three colour bytes). Renut kept resolves on the GPU: the CPU read whatever guest memory held (the random flat
  colours; a PC run had them too: pc_watch2). street12_resolve_writeback writes such a texture back at its read lock
  (render thread drained, GPU waited, tiled, endian swapped; 40 a match load, under 1 ms each on the console), with
  alpha 0xFF (street12_resolve_writeback_alpha_ff: the host target's alpha is 0, never written). The records then hold
  the PC's values and the crowd draws dim in the venue's light, as the user's Xbox 360 reference shows (Ryujinx ryu30).
- The Gym (World Tour): no longer black (court, walls, window light, crowd drawn); still darker than the emulated GPU's
  reference (out/pc_runs/census_wt): open.
- fifadllzf's machine copies (commit ecc9bf03): 64 of the DLL's hottest functions, +4-10 % fps at stock clocks
  (open play 55.4 fps against 50.1-53.5).
- Fetch-copy suffix reuse (commit 56118ac2): the crowd's 1.2 GB / 10 s of fetch copies down to 85-154 MB; render thread
  6.9 ms a frame (7.65).
- Audio: the docked match at stock clocks drops 200-500 game audio frames a 10 s window (the game's audio engine
  starved under CPU load; the 16-frame queue tried once made it worse: reverted, commit f42d5bfa). With the CPU at 1326
  MHz 13-55 a window, at 1428 MHz none.
- The release clock (OC2, with the DLL copies; docked): CPU 1224 MHz 56-59 fps, 1326 MHz 60 fps, 1428 MHz 60 fps and
  no dropped audio. GPU and memory stock throughout. The sys-clk config now has a section for FIFA's forwarder title
  (05E18FC95BE7C000: docked and handheld CPU 1428, GPU and memory not set) (SHA-256 fc720666...); the stock preset (no
  section) is /config/sys-clk/config.ini.street12-stock-preset. Handheld not measured yet (the console was docked).
- Frame pacing at 1428 MHz: open play 60.0 fps with about 1 % of frames at 31-37 ms (the game waits 5-18 ms at Swap for
  the render thread and misses one refresh); goal celebrations 44-46 fps for 10-20 s (GPU 14 ms).

## 30 fps release target (the user, 2026-11-30)

- frame_cap = "30" by default (Off keeps the 60 fps path). FIFA's simulation is timed: match clock against the console's
  clock 1.00x at 30 (F30a: 58 s in 58 s; F30b: 8 s in 8 s, 54 s in 54 s). Audio: 0 frames missed, 422 s of 48 kHz output
  in 423 s of play (the profile's "Hz" figures are its window lengths).
- Judder at 30 (F30a/F30b): light scenes reached the display one refresh after their release, a spike two: 0-6 images a
  10 s window held three refreshes (swap interval 2 the same). street12_present_two_refreshes holds each present until
  half a refresh before its frame's last refresh (F30c): release -> display 33.3 ms in every play window, 300 new images
  in 600 refreshes, 0 misses in most windows (2 in windows with 51 ms game frames: SD reads).
- EAAudioCore Dac (FIFA's audio engine thread) at 0x2D on core 3 (switch_thread_priorities / _cores): it was at the game
  threads' 0x3B on cores 0-2 (the user's handheld runs: 100-470 frames a window not ready).

## The legal notice (the user's design, WOTW-NX's layout)

street12_legal_notice.cpp: black, Roboto Bold heading and closing lines (yellow, red), Roboto Medium text; 10 s,
skippable after 3 s (A, B, +); the game held in CreateDevice until it ends. On the console it shows before the EA intro
and the game goes on after it (the user's own runs: "skipped after 3.0 s", "after 4.6 s").

## Shader variant predictor and compressed cache (base ports 509-510, 2026-12-05)

- Taken from the base's ac786c30 (not its later bnx5/bnx6 tags): the NRO's version 2 reader and the tools. Check: the
  tool rebuilds 1,076 of the console cache's 1,077 keys from our list (417 of 417 with --shipped-only).
- Calibration on FIFA's own lists (the console's pipeline_list.bin, 540 records, its first 350 as the sample):
  the predictor at its defaults reaches 93.4 % of the known game, at 120 neighbours 98.3 % (the misses: 6 of 7 vertex
  variants); tools/street12_vs_transplant.py (every vertex specialisation the sample gives, on every vertex shader:
  ~3 KB each) takes it to 99.3 %. So the release cache uses every prediction (no score cut) plus the transplant.
- The cache (out/predict, from the full console list; not in git: compiled from the game's shaders): 12,545 predicted
  pipelines + 6,848 transplanted vertex variants + the list (--shipped-only --generic), merged with the console's
  cache: 15,825 variants, 16.2 MB as version 2 (zstd 19, a 128 KB dictionary trained on the console's cache: 5.7x).
- Hardware A/B (docked, 30 fps, Indoor Court, a venue in no list; the same route): before (the old NRO and cache) 6
  compiles (137 ms average), 2 draws waited 313 ms; after 0 compiles, 0 waits, 832 hits, 832 frames unpacked in 31 ms,
  none failed, the cache file unchanged after the match. The two 400-600 ms frames at the match's start are the venue's
  load (in both runs). More stages briefly drawn with the generic variant while theirs is read (597 against 76): no
  waits. The first boot with the new cache writes its index (253 KB).
- Found on the way: Indoor Court's windows and wall panels draw as blue-white blocks (both runs): open.

## Switch controls and names (2026-12-05)

- Button prompts: tools/street12_make_glyphs.py draws 21 replacements (dist/switch/street12-nx/textures/replace): L/R,
  ZL/ZR, the sticks, - for Back, the trick list's R-stick gestures, and a Pro Controller in place of the Xbox 360 pad on
  the loading screens' controls cards (c5c5aa5b), the pause menu's Controls page (91c12ac7) and a small copy (475c9224).
  Each part of the pad sits where the 360 pad had its counterpart, so the cards' callouts point at the right buttons.
  Checked on the console: the trick list, the loading card (ZL Street Ball Control, ZR Sprint, A Shoot, B Pass), the
  Controls page.
- texture_tools.cpp fixes found on the way: a system-heap address (0xE0000000 and up) is a page further in physical
  memory (the replacement went into someone else's page); a linear base level's rows at the fetch's pitch; a header the
  game sets again gets the replacement again.
- Controls page: while a diagram is on screen the A/B/X/Y glyphs a frame binds first (the action list) show the match's
  buttons, the footer's (B back, A select) the menus'; input stays as the menus have it (B went back, console).
- Text: street12_locale.cpp patches the player's data/loc/locale.big into <cache>/street12_locale.big (Huffman t3db,
  CRC-32 MSB-first) with street12_locale_rules.txt; the VFS serves it (SetHostFileOverride). Console: ONLINE in the main
  menu, "your Nintendo Switch console" in the autosave notice, "Controller 1" on the Controls page.
- Open: the In-Game Manual opened from the pause menu after the Controls page showed "A BACK" on the console (correct,
  "B BACK", on the PC by the same route without the Controls page first); the console's log was flooded at the time
  (texture warnings, fixed in c203af8b), the repeat was cut by the sys-autopilot connection closing.

## Controls, pictures, the readback chain (2026-12-05, second session)
- Resolve write-back: below 512x512 the readback chain's levels are R16G16B16A16_UNORM on the host (high_precision_post)
  and were skipped; now converted to 8 bits (PC: 40 of 40 written, was 10 of 80; the crowd no longer random bright
  colours in the adidas Z5 venue). Console: Justin Chan Memorial's far stands still flat single colours: open.
- Controls page footer: reversed (A BACK / B SELECT) on tabs whose list has no A or B; the footer's glyph is now the
  frame's last bind of A / B (street12_footer_glyphs). Console: all three tabs B BACK / A SELECT.
- B on the Controls page works; the pause menu comes back ~7 s later, after the Settings save the page makes
  (09:24:03 in renut_036: 2.3 MB in 0.45 s). A per-read packet number was tried and reverted (no effect shown).
- Input: the game reads player 1 2.0 times a frame (every 16.6 ms at 30 fps). input_switch_latch_presses keeps taps
  and right-stick flicks made between reads.
- Pictures: the user's angled Pro Controller (tools/art) on the loading cards, the manual's Controls pages, the pause
  menu's Controls page and Customise Controls; the front one on Select Sides (icons and silhouettes). Console 720p and
  PC 1080p checked. The manual's Manual Lob Pass marker sits between Y and B (the 360 pad's face buttons were wider
  apart; a uniform scale cannot place all four).
- The console's profile was on Custom A (Shoot on Y); set to Classic on Select Sides (X), as the user's rule asks.
- Upstream since ac786c30: ports 511-561; candidates for the open picture faults: 535 (uam: a zero test folded wrong,
  text as white blocks in WWE 2K14), 521 (uam: a lost power of two, 4x colours), 544 (type-0 fetch by base page:
  crowd light maps), 558 (discarded targets cleared). 521 and 535 change the DKSH cache tag (the predicted cache must be
  compiled again).

## Ports 521/535, the manual's callout, input and speed (2026-12-05, third session)
- uam patches 9 and 10 (base ports 521, 535), cache tag uam110-sw8-bnx6: FIFA's 379 shaders and 15,199 cached variants
  compile to the same binaries as before, so neither port changes the picture. Release cache rebuilt: 15,884 variants
  (the bnx4 cache's 15,825 included; the console's own 583 retagged, their binaries unchanged), 16.3 MB. Console: index
  rebuilt at the first start, 0 runtime compiles in two sessions.
- In-Game Manual: c5c5aa5b2918104c.manual.dds (a leader from the Manual Lob Pass / Manual Tackle marker to Y) while the
  manual's footer is drawn; the loading cards keep the plain picture. Console: correct on page 3.
- Input latch: four 20 ms taps 400 ms or 150 ms apart moved the pause menu cursor exactly four places (none lost,
  none repeated); the log counts the presses the latch held (3 in a match of fake shots: A then B within 20-30 ms).
- Justin Chan Memorial, docked, 30 fps cap: 29.3-30.0 fps in every 10 s window; match clock 3:00 -> 2:22 in 38.2 s
  (1.00x); audio 98 windows, 0 requests without data, 0 saturated samples.
- Port 544 (type-0 fetch constants by base page) tried with its census: no such constant met on PC (adidas Z5) or on
  the console (Justin Chan Memorial), so it was not taken. The far stands' flat colours there remain open (the next
  step: RenderDoc captures, PC Vulkan against Ryujinx deko3d, per Appendix B).
- Settings save: the save is 0.45 s; the log is silent for the rest of the ~7 s return: still open.

## RenderDoc: Justin Chan Memorial (2026-12-05, Appendix B)
- Tools: RenderDoc 1.47 (out/downloads, not committed); tools/run_pc_rdc.ps1 now gives the game the explicit layer
  (VK_ADD_LAYER_PATH, VK_INSTANCE_LAYERS) and clears it for qrenderdoc (a portable copy cannot be registered per user;
  qrenderdoc with the layer asserted). Ryujinx: C:/github/STREET12-NX/.deps/emulator (exe, dotnet), data out/ryu-ult with
  the console's Settings save (its quick match is Justin Chan Memorial); a menu route by input_script is unreliable there.
- Reference: the game's own venue preview (Select Venue): blue court, lit centre with the logo, light graffiti walls.
  PC (Vulkan): washed white. Console and Ryujinx (deko3d): dark, teal, spectators flat saturated colours.
- The lighting is set from load-time read-backs: with street12_resolve_writeback=false the venue is black.
  At match load the game renders three 1024x1024 top-down probe views of the court (168 draws each), reads them back
  (16x16 / 8x8 / 4x4 and a 512x512), and the CPU writes the result into the court's BC3 light map (fetch base
  0xF8D21000 on PC: the deko3d light map is the probe image itself). The first probe draw outputs light map.rgb x alpha.
- PC: the light map's guest bytes are white (alpha 255) and stay white (re-hashed without store cards: unchanged), the
  probes white, read-backs ~0xE0-0xFF, the court shader 1.27-1.74 (clamped). deko3d: light map 0..0.65 (dark centre,
  bright sides), probes grey, read-backs 0x07-0x9D (Ryujinx = console, value for value). Same draws, same state: the
  two converge on different fixed points of the probe -> read-back -> light map loop.
- Crowd (deko3d): the atlas x vertex tint x 2 x a lighting term; at Justin Chan the product reaches ~2.0, so each
  spectator clamps to one colour (event 1832: 1.96, 0.15, 1.14).
- At adidas Z5 PC, Ryujinx and console agree (read-backs FF304B20...).
- Port 544's census: no type-0 fetch constants (PC and console).
- Fixed (2026-12-05, verified on PC Vulkan, Ryujinx and the console):
  - deko3d colour hand-over: a resolve left in its target's image (banjo_deko3d_color_handover) was not in the texture's
    own image, so the CPU read-back copied zeros (the 512x512 probe level). The write-back draws it out first
    (MaterialiseLocked); a failed draw-out is not published and the lock retries (written_resolves only on success).
    After it the console's read-backs equal the PC's value for value.
  - street12_resolve_writeback_alpha_ff now false: FIFA builds the venue's BC3 light map from these read-backs with
    their alpha as the RGBM multiplier; 0xFF made every light map white. Justin Chan now matches the game's own venue
    preview (blue court, lit centre with the logo, lit graffiti walls).
  - banjo_renut_point_minmax_radius false for FIFA: its Direct3D stores PointSizeMin x 16 (a diameter); read as a
    radius the 1-pixel minimum became 2, so the crowd's 159 one-texel light samples overlapped (each spectator read a
    neighbour's sample or the magenta clear).
  - street12_fetch_suffix_reuse false: with it the crowd's per-spectator records were mis-read (adidas Z5: black or
    one-colour spectators at either alignment). Console: 30.0 fps, render thread 10-15 ms a frame with it off.
- Fixed (2026-12-05, console A/B): The Dome's crowd drew dark on deko3d (2 of 2 runs with the shipped settings; the
  PC's is coloured). Hand-over on, copied resolves, or sasrt_gpu_target_wait_tracked off each gave the PC's picture;
  ssasr_resolve_cleared_as_clear off did not. The tracked wait skipped the barrier that orders a resolve's read of a
  target before the target's next write. Default now off: 30 fps, render thread unchanged.
- Hardened (Codex's reviews; no failure seen in the logs): a failed hand-over draw-out stays handed (retried), one whose
  target changed is marked lost and never published; the CPU read-back compares the resolves the render thread ran
  (not the ones asked for) after every job queued before the lock, with a log line if a lock beats its resolve (none in
  the runs below).
- Open, cosmetic: at Justin Chan a few distant spectators are tinted whole-body magenta in about 5 of 9 cold starts
  (logs P5 040-052), with every renderer setting tried (hand-over on/off, drawn/copied resolves, tracked waits on/off,
  kick reuse off). Ruled out: the probe read-backs (identical means in good and bad runs; no magenta texels in any
  write-back, any size), the resolve/lock race (instrumented, never fired), suffix reuse, kick reuse. Next: the fifth
  fetch's record bytes for one affected spectator (guest memory vs the bound upload).
- Match start (2026-12-05, logs P5 056-060): the earlier reading above was wrong. The variant counters are totals since
  the start; every cached variant is read at boot (441 in the menus), and a match's start adds no compiles or cache
  reads. What it did add: ~30 render target memory blocks made in its first frames on the render thread with the image
  heap's lock held (20-80 ms each; 3.6 and 15.5 s once in log 053). The new "region / zeroed / mapped" times on the slow
  block lines put the time in the GPU region's lock and placement, not the zeroing or the GPU mapping. Fixed by
  preloading: deko3d_targets.txt (next to the NRO) keeps the largest set of render target blocks a session had alive
  at once (30 blocks, 114 MB at 720p), and the next start makes them on a background thread into the target block
  cache (street12_target_preload_mb, 128 by default; 0 turns it off). Console: 30 of 30 made in 259-272 ms during the
  intro videos, the first match took 24 of its targets from them (4 made new; 20 slow ones before). The match's own
  memory, held from the start (1.07 GB of heap still free in the match); no change to the boot time or the menus'
  pacing. The 10 s after the first gameplay frames: longest frame 158 ms before, 42 ms after. Left: 3-4 frames of
  400-660 ms in the first 3 s of the intro fly-over (before kick-off) are the game thread's own work (render thread 5-30
  ms, GPU 9-33 ms, file reads 1.3 s in 15 s), the same in every build.
- Screenshots taken through sys-autopilot stall the display (0.3-1.1 s waits in Swap's frames-ahead limit, render
  thread and GPU idle): ignore those frames in logs of runs with captures.
- Controller callouts (2026-12-05): the Switch picture placed by one uniform scale and offset fitted to the 360
  pad's control positions (tools/street12_make_glyphs.py DIAGRAM_FIT) for the loading cards and the manual, refined for
  Customise Controls (CUSTOMISE_FIT); the manual's variant adds leaders for Move Player, Tactics and Through Pass /
  Rush GK. Checked on the console: the Basic Offence loading card, Customise Controls (all four face-button lines) and
  the manual's pages 3 and 4.
- Controller callouts still open: the Advanced Offence and Advanced Defence loading cards draw the same diagram texture
  as Basic Offence (c5c5aa5b2918104c) with two markers the fit cannot reach: Through Pass / Rush GK ends ~20 px short
  of X, Tactics ~18 px short of the D-pad's left arm (the manual's variant has leaders for both). A card's own variant
  needs a texture that tells the cards apart; one census of each card was not enough to find one reliably (the tips'
  glyphs change per load). Deferred.

## v0.90.0: the 30 fps clocks, the pairing pop-up (2026-12-05, fourth session)

- The lowest clocks for 720p/30 (the 30 fps cap, the release toml), measured with sys-clk's FIFA section changed live
  and the profiler's clocks line (logs/rex/rex_profile.log), in Justin Chan Memorial and The Dome (the most demanding):
  - Docked, GPU 768 and memory 1600 (stock): CPU 1020 (stock) is short: The Dome at 25-26 fps, 1 % lows 4-17, the
    match clock at 0.79x, up to 316 audio requests without data a 10 s window. CPU 1224: Justin Chan holds 30 fps, The
    Dome runs at 0.96x with 9-58 requests without data in every window. CPU 1326 and 1428: full speed and the same
    pacing as 1785 (1 % lows ~20-25, p90 35-42 ms, GPU ~10 ms a frame), but the audio still misses a 10 s window now
    and then (17; 7, 23, 18). CPU 1785 (Nintendo's own boost clock, the FIFA section's existing setting): no audio
    requests without data. The game thread needs the CPU, not the GPU or memory.
  - Handheld, CPU 1785 and memory 1600: GPU 384 (stock) holds 30.0 fps in The Dome with 15-18 ms of GPU a frame and no
    audio gaps; 461 takes ~13 ms. The section's handheld_gpu=614 is gone (stock).
  - The FIFA section now: handheld_cpu, docked_cpu and the charging CPU keys 1785, handheld_mem 1600; GPU stock in
    both modes. Stock CPU applies only from a fresh launch (sys-clk does not lower a clock when its key goes).
  - Handheld without a signed-in user: the title's Sign In does nothing with the virtual controller in handheld; the
    run used "Continue without saving".
- The controller pairing pop-up (the user: on entering Select Sides, up to four players, no interruptions in matches):
  the Select Sides screen's controller icon (street12_pairing_marker, 475c92245ee8ea73) drawn after 2 s without it,
  outside a live match, opens the system's controller applet (the SDK's ShowControllerApplet, already behind L+R+ZR:
  up to four players, No1-No4 = the game's players 1-4). Console, docked and handheld: shown on each entry to Select
  Sides, the Pro Controller as player 1, back to Select Sides with its assignment; not shown on later screens or in
  matches. The applet is asked for on the frame the screen's icon is first drawn (the log: the same millisecond); the
  2-3 s before it shows are the system applet's own start.

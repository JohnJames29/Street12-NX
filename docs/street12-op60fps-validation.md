# STREET12-NX — Operation 60 FPS Validation Report

Branch: `op-60fps` (`C:\github\STREET12-NX-ultimate`)  
Rollback checkpoint: `op-60fps-c3c-rollback` (`9dcd81c5`)  
Status: **Ready for the fourth OLED stock-clock retest (`768127a7`: Select Sides and movies confirmed good, matches still a bit stuttery).**  
No physical Nintendo Switch access was performed during PC/emulator development (`PES18-NX` retains exclusive hardware access). Physical OLED measurements, standalone host unit tests, PC live verify, Switch binary gates, and Ryujinx emulator runs are strictly separated below.

## Deliverables (Ready to Test)

| Artifact | Path | Size / Details |
| --- | --- | --- |
| Switch NRO (LTO + fresh aligned PGO) | `app/out/switch/renut.nro` | `121,269,552` B, SHA-256 `0E4239369DA7E2F74B5B3C72C5CA3BF2EDDD32F573BFF991C1D2C7950E3BB85D` |
| Copy-paste Switch folder | `out/switch_op60fps_copy/switch/street12-nx/` | `street12-nx.nro` (SHA-256 matched), `street12-nx.toml` (logging OFF), `deko3d_shaders.bin` + `.idx`, `pipeline_list.bin`, `deko3d_targets.txt`, `street12_locale_rules.txt`, `textures/replace/` (`25` DDS) |
| `bnx7` DKSH shader cache | `out/ryu-ult/sdcard/switch/street12-nx/deko3d_shaders.bin` | `14,692,457` B (`.idx` `126,496` B) |
| Pipeline list | `out/ryu-ult/sdcard/switch/street12-nx/pipeline_list.bin` | `1,699,240` B |
| Defaults config (compiled in) | `app/street12_switch_defaults.toml` | `frame_cap = "60"`, `720p` handheld / `1080p` docked, DRS OFF, `nier_resolve_level_readback = false`, `switch_thread_priorities = "EAAudioCore Dac=0x2D,MoviePlayer2 Decode Thread=0x32,RenderThread=0x33,Main XThread=0x35"`, `input_stick_outer_ring_pct = 88`, `sasrt_target_block_cache_mb = 320`, `street12_target_preload_mb = 320` |

## Fourth Round: Match Smoothness and Audio, After the OLED Session of `768127a7` (2026-12-24)

The user confirmed Select Sides and the movies on the OLED. Left: matches a bit stuttery, occasional audio stutters. Logs: `out/console/oled_768127a7/` (stock clocks, handheld). Everything below was done on the PC and in Ryujinx. **Its effect on the console is not measured yet.**

### What the logs show

- Matches run at ~55-59.7 fps with almost no frame over 33 ms outside loads: the stutter is 15-40 repeated images in 10 s, not single long hitches.
- **The frame limiter gave time away.** It timed each frame from the one before, so a late frame moved all later ones back and was never made up for: at 57 fps it still waited 97 ms a second.
- **The mixer was asked by the clock alone.** EA's mixer keeps three blocks (16 ms) ready; when it was later than that, silence went out in place of its block (1-17 times in 10 s of a match), with up to 50 ms of sound still queued behind it.
- The limiter of the audio mix took 23 % of the mixer's thread, the blend of the skeletons 13 % of RenderThread's.
- The `[display]` line's "images never shown" assumes that the display takes the newest image. The Switch's takes them in order (`sdk/src/ui/presenter.cpp`), so they are shown; the line now also counts in order.

### Changes

1. `street12_frame_debt_ms = 16` (`app/src/renut_engine/frame_debt.h`, `display_sync.cpp`): the time a late frame took is made up for by the next ones that end early, up to half a refresh each and one refresh in all. Up to that much more input lag in heavy scenes. `tools/tests/frame_debt_test.cpp`, with frame costs like the OLED's: 58.0 -> 60.0, 56.9 -> 59.7 and 55.7 -> 58.9 fps; repeated images in 10 s 20 -> 0.3, 31 -> 2.7 and 43 -> 11.
2. `audio_switch_wait_for_mixer`, `audio_switch_late_fill_ms = 32` (`switch_audio_system.cpp`, `app/src/cpu/street12_audio_ring.cpp`): a frame is asked for when the game has a block ready and made up for when it was late; a buffer the device gave back waits up to 32 ms for its frames while the other two play.
3. Six hand-written ARM versions of match functions (`app/src/cpu/hot/street12_hand_natives.h`): the audio limiter, convolution, resampler, two mixers and the skeleton blend. The match module was regenerated with them.

### Checks

The PC was also running another project's build during these runs, so separate Ryujinx runs differ by up to 20 % for the same NRO. Ratios between runs are weak evidence; the in-run comparison is not affected.

| Check | Result |
| --- | --- |
| PC verify (`r4_verify3`, 330 s, match) | 1,334,366,768 flush checks, 0 switched; 594,735,156 folded loads, 235,369,943 promoted calls, 170,894,664 link-register write-backs, 7,290,801 call reloads, 72,896,051 stack forwards: 0 differences |
| Natives against the originals (fuzz test in Ryujinx) | six functions, 2,396-4,584 calls each, 0 differences; deliberate errors are found in all six |
| Guard, tutorial with sound (`r4_guard_tut`) and big arena (`r4_guard_dome`) | 46,480 and 76,997 calls compared, 0 differences |
| `pgo_profile_check.py`, `fixed_ctx_check.py` | 0 / 0; 109,957 functions, 0 / 0. New profile: a 5v5, a big arena, the attract movie, a tutorial with sound |
| Frame debt, switched off and on every 6 s in one 5v5 (`r4_f_ab`, `banjo_renut_ab_target = 1001`) | 49.6 fps on, 44.7 off (24 windows of 10 s, +4.9 +- 0.8; higher in 22 of 24) |
| `768127a7` against this code, same 5v5 back to back (`r4_old_5v5`, `r4_new2_5v5`) | 45.7 -> 52.2 fps; RenderThread 15.8 -> 14.8, Main 15.7 -> 13.6 ms a frame (one pair, before the last audio fix) |
| Holes inside the game's sound, tutorial, 90 s (`r4_f_offtut`, `r4_f_tut`) | 226 -> 0 |
| All silence in the same runs, frames of 5.3 ms | 1,037 -> 1,476: the mixer was overloaded (41 fps) and no output rule can make up for that. In a lighter pair (`r4_off_tut`, `r4_new_tut`) 309 -> 192 |
| Simulation of the output with the OLED's kind of load (mixer 60 % busy, 1 block in 100 late) | silent frames in 10 s 52-57 -> 0; sound up to 25 ms later after a stall |
| Select Sides twice (`r4_f_ss`) | applet both times, original size, no gap |
| Boot and Practice Arena (`r4_f_practice`) | CRT screen 8.16 s, `c14dad253414145a` found |
| Traps, critical errors, shaders compiled during play | 0 in all runs of the final NRO |

Matches in Ryujinx lack audio data in every build (its 3 cores do not keep up with the mixer), so the audio fix could not be tested in a match with full sound.

### Retest on the OLED

1. Copy `out/switch_op60fps_copy/switch/street12-nx/` to `sdmc:/switch/street12-nx/` (NRO SHA-256 `0E4239369DA7E2F74B5B3C72C5CA3BF2EDDD32F573BFF991C1D2C7950E3BB85D`; logging is off).
2. Play a match in Justin Chan Memorial and one in a larger arena: smoothness, and sound during busy moments.
3. If input feels later, set `street12_frame_debt_ms = 0` (or 8) in `street12-nx.toml`. If the sound is worse than before, set `audio_switch_wait_for_mixer = false`.
4. If something still stutters, set `log_level = "info"`, `log_file_writer = true` and `switch_profile_stacks = true` for one session. The `[display]` line now has the images repeated in 10 s and the time made up for; the `audio:` line of `rex_profile.log` has the frames held and the buffers filled late.

## Third Round: After the OLED Retest of `edcc87fd` (2026-12-24)

The user's retest at stock clocks failed three items: the Select Sides controller was oversized and its highlight still had a gap, the idle and tutorial clips were slow, and matches stuttered. Everything below was done on the PC and in Ryujinx. **Nothing here has been measured on a console yet.**

### 1. Select Sides

- The controller has its original size again (`tools/street12_make_glyphs.py`). The highlight is now flush because its own texture is replaced too: `49d1a59ed6fe3db0.dds` (new) with `475c92245ee8ea73.dds` and `9d297de2f1e68c6e.dds`.
- `r3_final_ss`, `r3_final_ss2`, `r3_end_ss` (Ryujinx): entry #1 and re-entry #2 show no gap on red, blue, green and yellow, clean "not playing" silhouettes, and the pairing applet opened both times.

### 2. Movies (`.vp6`)

- `edcc87fd`'s changes were in the staged NRO (SHA-256 matched), but they did not reach the cause. On the OLED, `Attract_video.vp6` (38.2 s) took 58.5 s: the game's decoder needed ~52 ms a picture, in a chain of jobs that more cores cannot shorten, and a movie is paced by its pictures (29.97 a second). Reading, presentation and `frame_cap` were not the limit (60 fps presented).
- `app/src/cpu/street12_vp6_ffmpeg.cpp` decodes the pictures with FFmpeg. FFmpeg's own loop was only ~15 % faster than the game's in Ryujinx, so `sdk/thirdparty/FFmpeg/libavcodec/vp6_rows.h` replaces it: a faster Huffman reader, and a second thread (`street12_vp6_helper.h`) that renders rows while the first still reads.
- A tutorial plays over a match that is still being rendered, and the Job Manager's threads have the lowest priority. They are raised (`street12_vp6_priority`, `0x32`) while a movie plays and put back 0.25 s after it.

| Ryujinx (`r3_val_tut4`; the final NRO is under Checks) | FFmpeg's loop | Rows + helper + priority |
| --- | --- | --- |
| Attract movie, decoding a picture | 27.5 ms | 8.8 ms |
| Tricks tutorial over the match, decoding | 35-38 ms | 4.8-9.9 ms |
| Tricks tutorial over the match, pictures a second | 21.7-24.2 | 29.8-30.3 |
| Tutorial, audio requests without data in 10 s | 197-455 | 0-6 |

- `tools/tests/vp6_bench.cpp`: all pictures of all 19 movies are the same as FFmpeg's loop gives (PC); 240 pictures of two movies on ARM code (Ryujinx). Against the game's own decoder a sample differs by 3 at most (`street12_vp6_ffmpeg = 2`).

### 3. Matches

- `f383e8e7` against `edcc87fd` differs only in the late-snap removal, fewer texture probes, `nier_resolve_level_readback = false` and movie settings. The limit on the OLED is the CPU: Main and RenderThread need ~13 ms each of a 16.7 ms frame and spend 15-18 % of the time ready without a core; big arenas ran at ~48-55 fps in both builds.
- 427 more hot functions of the match module are localized (`localized_fifadllzf.txt`), and the module was regenerated from clean: `edcc87fd`'s hot copies had been made without the late optimisation passes.
- The match module is now built with the profile (`STREET12_MODULE_PGO`), trained on a 5v5, a big arena and the attract movie. `tools/street12_limiter_select.py` removes 62 unpredictable branches from the audio limiter.
- Tried and not kept: Main on core 0, EA's mixer on cores 1-2 and the ring cleaner on core 3. A scheduling model fitted to the OLED's logs gave about +1 fps, but for Ryujinx's 3 cores it predicted +2.5 fps and the same 5v5 match measured 2-3 fps less (48.3 and 48.9 against 51.0; one run with the old layout). The thread layout is `edcc87fd`'s; the other one is described in `app/street12_switch_defaults.toml` for a console test.
- Expect the gain from the code itself (localized and profiled match module) and nothing from scheduling. Its size on the OLED is not known: Ryujinx showed no clear difference from `edcc87fd` in the same match (51.0 against 50.3 fps, one run each).

### Corrections to earlier rounds

- The guard never checked a `fifadllzf` copy before this round: `tools/localize_native.py` recorded a code hash the game did not have, so every copy was switched off in guard builds. Fixed; the copies of earlier rounds are covered by the results below.
- "`0` `without data`" and "`0` silent gaps" in the Ryujinx tables below were searched in `renut_001.log`, but those counts are in `rex_profile.log`. In Ryujinx's matches audio has always lacked data (`e850_runC_720p_jc`: 1,202-1,498 requests in 10 s; the final NRO in the big arena: 394-1,039), because it runs them below full speed on 3 cores.

### Checks

| Check | Result |
| --- | --- |
| PC verify (`r3_verify2`, 330 s, match) | 1,339,180,710 flush checks, 0 switched; 555,206,386 folded loads, 238,996,531 promoted calls, 168,114,138 link-register write-backs, 6,833,142 call reloads, 82,140,792 stack forwards: 0 differences |
| Guard, dense (`r3_guard2_5v5`) | 472 copies, 4,078,252 calls compared, 0 differences; the match froze under this setting |
| Guard, normal density (`r3_guard_n_dome`) | 507 copies, 67,163 calls compared, 0 differences; the match played on |
| `pgo_profile_check.py` | 0 not in the profile, 0 changed (`vp56.c`, `vp6.c`, `street12_vp6_ffmpeg.cpp` and `xboxkrnl_audio.cpp` changed after the training and are built without one) |
| `fixed_ctx_check.py` | 109,949 functions, 0 change `x27`, 0 unbridged calls |
| Big arena on the final NRO (`r3_end_dome`) | 3:00 to 1:50 on the match clock, no freeze, no errors, `DKSH cache` 0 added |
| Same 5v5 match, three builds (`r3_ab_new`, `r3_ab_oldcores`, `r3_ab_edcc`) | 48.3, 51.0, 50.3 fps; silent gaps in 10 s 48, 40, 32 (17-60 already in `edcc87fd`) |
| Movies on the final NRO (`r3_end_tut`) | 29.9-30.4 pictures a second, 3.0-9.4 ms each, 0 failed; 0-11 audio requests without data in 10 s once the tutorial runs, 143 in the window where it starts |
| Select Sides on the final NRO (`r3_end_ss`) | both entries: applet opened; the screenshot of #2 has no gap |
| Boot and Practice Arena on the final NRO (`r3_end_practice`) | CRT screen 8.21 s with sound, `c14dad253414145a` found |

The PC verify and the guard ran before the last Switch-only change (threads, one audio log line), which touches no game code.

### Retest on the OLED

1. Copy `out/switch_op60fps_copy/switch/street12-nx/` to `sdmc:/switch/street12-nx/` (NRO SHA-256 `61BE64B6791E5F8FA7969A27358A4125E3492B802CFED7FDE5967FEC59B48471`; logging is off).
2. Select Sides, twice: size, no gap, applet.
3. Let the attract movie play, then Match Setup, Y, Tutorial Videos: speed and sound.
4. Matches in Justin Chan Memorial and in larger arenas.
5. If something still stutters, set `log_level = "info"`, `log_file_writer = true` and `switch_profile_stacks = true` for one session: the `[vp6]` lines of `renut_001.log` have the movies' rate and decoding time.

---

## Real OLED `f383e8e7` Root-Cause Breakdown (`out/console/oled_f383e8e7/`)

User confirmed stutters persisted even with logging turned OFF — proving the issues were real runtime bottlenecks, not logging overhead. Stock clocks, no OC:

1. **Stuttery display pacing (`display_sync.cpp`):** The `+1/+2 ms` re-lock stretch added on `f383e8e7` caused `19–61` dropped frames / 10 s (`350+` misses, `63–85` two-refresh gaps) in Matches 2–3 (vs `0–2` dropped / `0` misses on `e85080b6`).
2. **Remaining `RenderThread` XXH3 overhead (`texture_tools.cpp`):** `probeTexels` (`4.25%`) + `handleTexture` (`2.09%`) still burned `6.34%` of `RenderThread` in Match 1.
3. **Unnecessary level resolve readbacks (`nier_resolve_level_readback`):** Port 626 readback burned `6.79%` of `renut render` in Match 1, `1.22%` of total CPU in Match 2, and `68.1%` of `renut render` during `WT_Intro.vp6`, splitting render passes twice per frame.
4. **Unlocalized hot `fifadllzf` & VP6 code + `.vp6` read-ahead bypass:** `25` Match 1–3 hotspots (`1,575` samples, 5 on `RenderThread`) and `8` VP6 decoder hotspots (`69.3%` of `Job Manager` during `WT_Intro.vp6`) were unlocalized, and `128 KB` `.vp6` reads bypassed the `256 KB` window (`kSubmissionMaxFraction = 4`).
5. **Select Sides controller highlight gap (`tools/street12_make_glyphs.py`):** `475c92245ee8ea73.dds` and `9d297de2f1e68c6e.dds` used `valign=0.0, zoom=0.88`, leaving transparent padding between the Pro Controller bottom grips and the colored P1–P4 highlight bars.

## Changes Implemented Since `f383e8e7`

1. **`app/src/renut_engine/display_sync.cpp`:** Reverted `+1/+2 ms` re-lock stretch back to upstream `banjo_display_sync_no_late_snap`.
2. **`app/src/renut_engine/texture_tools.cpp`:** Reduced `kFastCleanSize = 8192`, `kProbeCount = 16` / `kProbeBytes = 16`, throttled `g_watched` when `replaceChecked`, staggered clean re-probes to `curFrame + 60 + (fastIdx & 31u)`.
3. **`app/street12_switch_defaults.toml`:** Disabled `nier_resolve_level_readback = false` (bit-exact `abs_diff mean=0.0000 max=0` on PC Select Match Type; PC render thread `1.20–1.31 ms` -> `0.96–1.01 ms`), set `switch_thread_priorities = "EAAudioCore Dac=0x2D,MoviePlayer2 Decode Thread=0x32,RenderThread=0x33,Main XThread=0x35"`.
4. **`sdk/src/filesystem/devices/host_path_file.cpp`:** Added `street12_vp6_readahead_kb = 1024` at the `fnv_io_bink_read_ahead` site so `128 KB` `.vp6` reads stay inside `window_size / 4 = 256 KB`.
5. **`app/src/cpu/hot/localized_fifadllzf.txt` & `app/generated/fifadllzf/hot/`:** Added `8` VP6 decoder hotspots + top `25` Match 1–3 unlocalized hotspots (`130` bulk copies in `12` shards), then ran `card_groups.py`, `vec_const_fold.py`, and `vec_unaligned_loads.py`.
6. **`tools/street12_make_glyphs.py` & `dist/switch/street12-nx/textures/replace/`:** Changed to `valign=1.0, zoom=1.0` with boxes `(2, 2, 128, 90)` and `(0, 0, 92, 64)`; regenerated only `475c92245ee8ea73.dds` (SHA-256 `556377B11DC28DEAAF972479BFE30B23907C9D823A5FC041211F193784FD1BF0`) and `9d297de2f1e68c6e.dds` (SHA-256 `45A3FB31A693323CF575DEC3ECA52F03F25D2E2A902BFC432AE9B8F6CD037CF7`).
7. **Staged player `out/switch_op60fps_copy/switch/street12-nx/street12-nx.toml`:** Restored `log_level = "off"`, `log_file_writer = false`, `switch_profile_stacks = false`.

## Post-`f383e8e7` Verification Results (Strictly Separated)

### 1. PC Live Verification (`renut.exe`, audio ON)
- **`vp6_idle_pc` (`bootflowintro_MARKER.vp6` / `Attract_video.vp6`):** Locked **`60.00 fps`** (`16.67 ms`, `1%` low `54.55–55.17 fps`, `0.1%` low `53.69–55.17 fps`, render thread `0.40–0.55 ms`, GPU `0.81–1.16 ms`), `0` `SLOW: read`, `0` level resolve readbacks.
- **`post_f383_pc_verify` (`240 s`, audio ON):** **`0` real `[verify]` diffs** (`524,960,385` flush checks / `0` switched, `449,667,482` folded loads, `117,790,327` promoted indirect calls, `38,106,471` PCR critsecs, `4,032,706` call reload forwards, `37,694,160` stack forwards); `0` level resolve readbacks; `c14dad253414145a` hit (`frame 22,628`).

### 2. Switch Binary Gates (In-Place LTO + Fresh Aligned PGO)
- Training: `postf383_pgo_5v5` (`380 s`) + `postf383_pgo_vp6` (`150 s`) merged into `875` `.gcda` files in `pgo-inplace/` (`summary runs = 2`, `sum_max = 1,606,017,412`).
- `app/out/switch/renut.nro`: `120,106,288` B, SHA-256 `3BF5B8C88BDD6AA251D9473683600D0864C30A585257C3FCB61399694D4BC340` (`BANJO_PGO=use`, `BANJO_SWITCH_LTO=ON`, `SASRT_HOT_IN_PLACE=ON`).
- `tools/pgo_profile_check.py`: **exit `0`** (`display_sync.cpp` `102`, `texture_tools.cpp` `144`, `host_path_file.cpp` `177`, `render/textures.cpp` `349`, `render/draw.cpp` `1178`, `backend/queued.cpp` `182` — all `0` missing / `0` changed).
- `tools/fixed_ctx_check.py`: **exit `0`** (`108,953` funcs; `0` change `x27`, `0` unbridged calls).
- String checks: `menu shortcut: controllers` = `False`; `CRT bootup screen shown` = `True`, `input_stick_outer_ring_pct` = `True`, `street12_vp6_readahead_kb` = `True`.

### 3. Ryujinx Emulator Validation (**Emulator-Only — NOT Physical Switch Performance**)

All runs used final LTO+PGO `app/out/switch/renut.nro` with **audio ENABLED**. All 5 runs had **`0` errors** (`0` level resolve readbacks, `0` `tw/td trap`, `0` `audout` fail, `0` `without data`, `0` silent gaps) and **`DKSH cache ... 0 added`**:

| Run | Mode / Target | Outcome | Key Metrics |
| --- | --- | --- | --- |
| `postf383_val_selectsides` | Select Sides #1 -> back -> #2 (`320 s`) | PASS | `475c92245ee8ea73` & `9d297de2f1e68c6e` replaced + pairing applet opened on Entry #1 (`frame 10279`, `BF9E84C0`) & Re-entry #2 (`frame 14739`, `BFA0AB00`); `DKSH 842 hits, 0 added`; `320` full XXH3 (`frame 15228`); `59.36–59.88 fps`, render thread `4.19–5.74 ms` |
| `postf383_val_ss_pic` | Select Sides screenshot (`255 s`) | PASS | Visual check (`captura_006_0240s.png`): **zero gap** across P1 (red), P2 (blue), P3 (green), P4 (yellow) highlight bars & NOT PLAYING silhouettes |
| `postf383_val_vp6` | Attract VP6 idle (`150 s`) | PASS | `60.00 fps` (`16.67 ms`, `1%` low `51.72–54.67 fps`, render thread `1.73–1.86 ms`), `DKSH 842 hits, 0 added`, `0` slow `.vp6` reads, clean PNG |
| `postf383_val_practice` | Practice Arena (`280 s`) | PASS | `48` target blocks listed (`296 MB`), `c14dad253414145a` hit (`frame 8884`), held across pause/resume; `DKSH 842 hits, 0 added`; `58.34–59.87 fps`, render thread `3.28–4.10 ms`; `EAAudioCore Dac` kept at `0x2D` |
| `postf383_val_1080p_jc` | `1920x1080` docked 5v5 JC (`340 s`) | PASS | `2,169,559` draws, `DKSH 845 hits, 0 added`, `48 kept` (`0 dropped`), `384` full XXH3 (`frame 12181`), all 3 name-plate markers hit (`frame 12373`), `39.86–41.30 fps` (emulator CPU), `1` slow `.vp6` read, `EAAudioCore Dac` `0x2D`, clean PNG (`captura_005_0301s.png`) |
| `postf383_val_720p_jc` | Forced `1280x720` 5v5 JC (`340 s`) | PASS | `2,329,619` draws, `DKSH 849 hits, 0 added`, `48 kept` (`0 dropped`), `384` full XXH3 (`frame 12340`), all 3 name-plate markers hit (`frame 12855`), `39.95–42.50 fps` (emulator CPU), `2` slow `.vp6` reads, `EAAudioCore Dac` `0x2D`, clean PNG (`captura_005_0300s.png`) |

## Physical Switch OLED Stock-Clock Retest Checklist (Post-`f383e8e7`)

Test at **stock clocks** (no CPU OC). Preserve existing saves.

1. **Deploy:** Copy `out/switch_op60fps_copy/switch/street12-nx/` to `sdmc:/switch/street12-nx/` (`street12-nx.nro` SHA-256 `3BF5B8C88BDD6AA251D9473683600D0864C30A585257C3FCB61399694D4BC340`; `street12-nx.toml` has `log_level = "off"`, `log_file_writer = false`, `switch_profile_stacks = false`).
2. **Big-arena pacing (no logs):** Play Justin Chan & larger arenas at stock clocks; verify smooth pacing without the `f383e8e7` dropped-frame stutters (also confirm clean lighting/exposure/shadows/spectators with `nier_resolve_level_readback = false`).
3. **Idle & tutorial `.vp6` clips:** Let the attract video play and open a tutorial clip; verify smooth playback and synced audio without stutters.
4. **Select Sides UI:** Confirm P1–P4 colored highlight bars and faded "NOT PLAYING" silhouettes sit flush beneath the Switch Pro Controller bottom grips with zero gap, and the pairing applet still opens cleanly on entry #1 and re-entry.
5. **Regression sanity:** Confirm unskippable 8 s CRT bootup + audio, Practice Arena Xbox physical controls across pause/resume, skill moves, and `L+R+ZR` shortcut stays removed. (Only re-enable logging temporarily if a stutter persists so we can capture the new `renut_001.log` / `rex_profile.log`.)

---

## Previous Round: Real OLED `e85080b6` Root-Cause Breakdown (`out/console/oled_e85080b6/`)

Stock clocks, no OC, handheld `1280x720`:

- **Frame-pacing / choppiness (`Match 1` `47.1 fps`, `1%` low `27–36 fps`; `Match 2` `45.0 fps`; Practice `60.00 fps`, `1%` low `46–51 fps`):**
  - `RenderThread` (`76.0–94.4%` CPU) burned `9.00%` (Match 1) / `5.41%` (Match 2) in `XXH_INLINE_XXH3_64bits_update` inside `texture_tools.cpp` (`probeTexels()` ran `65` XXH3 updates per bound `<=512x512` texture every frame, plus dynamic-texture backoff was reset by line 956 on `!dumping` mutations).
  - `display_sync` stayed permanently un-anchored (`banjo_display_sync_no_late_snap` fired `14,482` times; `release -> display 0.0 ms`).
  - `deko3d_targets.txt` lists `48` blocks (`296 MB`), but the old `160 MB` default truncated preload to `18 of 48` blocks (`159 MB`).
  - `banjo_late_input = true` added overhead with no benefit (`first reads on the swapping thread 0, on another 302`).
- **Audio thread priority regression:**
  - `audio_xma_kick_thread_priority = 50` (`0x32`) accidentally downgraded `EAAudioCore Dac` (`0x2D -> 0x32`, lower number = higher priority on Horizon).
- **Skill-move input accuracy:**
  - FIFA Street `sub_83463478` applies deadzone `8689` (`26.5%`) and quadratic scaling `(len - 8689) / (32767 - 8689)`, crushing Switch circular stick rims (`~80–88%`).
  - `SwitchInputDriver` polled on `EnumerateDevices`/`SetDeviceVibration`/`GetKeystroke` and wiped `latch_frame` on `SwapCount()` changes, leaving `0` right-stick flicks latched in 9 min on OLED.

## Changes Implemented Since `e85080b6`

1. **Frame pacing & `RenderThread` overhead (`app/src/renut_engine/texture_tools.cpp`, `display_sync.cpp`, `xboxkrnl_audio.cpp`, `app/street12_switch_defaults.toml`):**
   - `texture_tools.cpp`: when `!dumping`, fast-skip formats outside `{k_DXT1, k_DXT2_3, k_DXT4_5}` before `g_mutex`/hashing; guarded `watch.mismatches = 0` with `if (dumping)` so the `> 4` -> `+30` frame dynamic-texture backoff works; renamed `FastCleanEntry::frame` -> `nextCheckFrame` with staggered `curFrame + 8 + (fastIdx & 7u)` clean re-probe; added 10 s `full XXH3` counter log.
   - `display_sync.cpp`: when `refreshes == 1 && !multi && release > previous + frame && NoLateSnapOn()`, snap straight onto `release` (`*anchored = true`) within `2 ms`, or nudge forward `min(overshoot, 1 ms)` when not behind so `display_sync` re-locks onto the vsync grid within `<= 8` frames.
   - `xboxkrnl_audio.cpp`: added Horizon `svcGetThreadPriority(&cur_prio, CUR_THREAD_HANDLE) == 0 && cur_prio <= kick_prio` guard so `EAAudioCore Dac` stays at `0x2D`.
   - `street12_switch_defaults.toml`: `banjo_late_input = false`, `renut_limiter_spin_hint = true`, `input_stick_outer_ring_pct = 88`, `sasrt_target_block_cache_mb = 320`, `street12_target_preload_mb = 320`.
2. **Skill-move input accuracy (`sdk/include/rex/input/switch/switch_stick_math.h`, `switch_input_driver.{h,cpp}`, `tools/tests/switch_skill_input_test.cpp`):**
   - Pure radial `NormalizeStickOuterRing` (default cvar `100`, Switch default `88%`), `ApplyRadialDeadzone`, and `RightStickFlickTracker` (`kFlickFar=55%`, `kFlickNear=30%`, mid-return `peak >= 1.2x current`, non-consuming `ObserveSample` / consuming `Apply` only in `GetDeviceState`).
   - Skips `flick_tracker` for `sideways_single` Joy-Cons; preserves `L+R+ZR` shortcut removal, `PLUS+MINUS` menu combo, and `input_xbox_layout`.
3. **CRT channel-flip bootup screen + synced TV audio (`app/CMakeLists.txt`, `app/src/street12_legal_notice.{h,cpp}`, `app/src/renut_app.h`, `app/src/renut_engine/gpu/d3d/hooks/device.cpp`):**
   - Native ImGui recreation of `Street12-nx_Legal_Screen.html` (`STREET12` preset, `8.00 s` timeline, 4:3 CRT bezel, red LED, snow/sync bar/jitter, `CH 02`/`CH 03`/`CH 04` OSD, amber/red banners, Legal Readability Lock, yellow progress bar, glass sheen/scanlines/aperture grille/vignette). Added `Roboto-Regular.ttf` and `Cousine-Regular.ttf` to embedded fonts.
   - All skip buttons removed completely.
   - Procedural 48 kHz stereo `BootSynth` TV sound FX via `audout` on Switch / SDL3 on PC, with `g_audio_stop` safety store before `join()` and `ShutdownLegalNotice()` on early exit.
   - Moved `street12::WaitForLegalNotice()` to right before `Direct3D_CreateDevice_hook` returns `S_OK` so D3D setup completes in the background while the bootup sequence plays (still before XAudio opens or first game draw).

## Verification Results (Strictly Separated by Environment)

### 1. Standalone Host Unit Test (`tools/tests/switch_skill_input_test.cpp`)
- Compiled with `llvm-mingw` `clang++.exe -std=c++20 -O2 -Wall -Wextra -Werror`:
- **`switch_skill_input_test: PASS (26 check groups)`** (mirrors `sub_83463478` quadratic deadzone `8689` / range `32767`).

### 2. PC Live Verification (`renut.exe`)
- **CRT bootup + SDL3 audio:** `[street12] CRT bootup screen shown (1280x720, 8.00 s, unskippable)` -> `boot audio started (SDL3, 48 kHz stereo, 8.00 s)` -> `Guest D3D device (type 1)` created during animation -> `boot audio closed cleanly (SDL3, 8.00 s rendered)` -> `CRT bootup screen done after 8.05 s` (ignored `2.5:A, 3.0:B, 3.5:START, 5.0:A`).
  - Note: PC pixel capture of ImGui overlays shows black due to the documented PC-only dual-ImGui architecture (`app/src/renut_engine/overlays/app_imgui.h:6-12`: `rexruntime.dll` owns `ImGuiDrawer` while `renut.exe` links a separate context). Switch statically links a single Dear ImGui context.
- **PC 5v5 verify (`240 s`, audio ON):**
  - **`DIFF_COUNT=0`**: `476,760,680` flush-mode checks (`0` switched), `326,002,743` folded loads, `141,182,245` promoted indirect calls, `38,302,217` PCR critsec owners, `715` `r1` mirror calls, `84,524,430` LR write-backs, `3,819,680` call reload forwards, `65,557,475` stack forwards.
  - Only `320` full XXH3 hashes by frame `37,052`; Select Sides `475c92245ee8ea73` and play marker `cac4560ad398d40e` both hit.

### 3. Switch Binary Gates (Final In-Place LTO + Fresh Aligned PGO)
- Fresh PGO training (`pgo_gen_e850`, `400 s` live 5v5 in Ryujinx, audio ON): `banjo_pgo_1.stream` (`13.2 MB`) merged into `875` `.gcda` files in `pgo-inplace/` (`sum_max = 898,526,952`).
- `app/out/switch/renut.nro`: `119,774,512` B (`BANJO_PGO=use`, `BANJO_SWITCH_LTO=ON`, `SASRT_HOT_IN_PLACE=ON`).
- `tools/pgo_profile_check.py`: **exit `0`** (`texture_tools.cpp` `144` funcs `0/0`, `display_sync.cpp` `102` funcs `0/0`, `switch_input_driver.cpp` `251` funcs `0/0`, `xboxkrnl_audio.cpp` `192` funcs `0/0`, `d3d/hooks/device.cpp` `110` funcs `0/0`, `street12_legal_notice.cpp` `76` funcs `0/0`).
- `tools/fixed_ctx_check.py`: **exit `0`** (`108,931` funcs; `0` change `x27`, `0` unbridged calls).
- String checks: `menu shortcut: controllers` absent (`False`); `input_stick_outer_ring_pct` and `CRT bootup screen shown` present (`True`).

### 4. Ryujinx Emulator Validation (**Emulator-Only — NOT Physical Switch Performance**)

All runs used final LTO+PGO `app/out/switch/renut.nro` with **audio ENABLED** (`nfsmw_captura_max = 6`). Every match run logged `[audio] keeping XMA kick thread 00000019 priority 0x2D (already >= 0x32)`, `[audio] raised XMA kick thread 00000009 priority to 0x32 (mask kept)`, **`0` `tw/td trap`**, **`0` `audout` failures**, **`0` `without data`**, **`0` silent gaps**, and **`0` added to DKSH cache**.

| Run | Mode / Target | Outcome | Key Metrics |
| --- | --- | --- | --- |
| `e850_runA_crt` | Bootup (`40 s`, `4:A,4.4:B,4.8:START`) | PASS | `CRT bootup screen shown` -> `boot audio started` -> `closed cleanly (8.00 s rendered)` -> `done after 8.19 s` -> `SwitchAudioSystem: audout 48000 Hz, 2 ch`; **`48 of 48` target blocks preloaded (`296 MB`, `296.0 ms`)** |
| `e850_runB_practice` | Practice Arena (`280 s`) | PASS | `c14dad253414145a` hit (`frame 8920`), pause/resume held solidly (`9447` -> `11753`, `0` spurious flaps); `128` full XXH3 hashes |
| `e850_runB_selectsides` | Select Sides #1 -> back -> #2 (`260 s`) | PASS | Entry #1 (`frame 9428`, `BF9E88C0`) + Re-entry #2 (`frame 10125`, `BFA0ABC0`): `475c92245ee8ea73` replaced & pairing applet opened both times, `0` misses, `0` repeats; `320` full XXH3 hashes |
| `e850_runC_1080p_jc` | `1920x1080` docked 5v5 JC (`340 s`) | PASS | `1,626,909` draws, `DKSH` `0` added, `384` full XXH3 (`frame 10319`), all 3 name-plate markers hit (`frame 10513`), `release -> display 49.3 ms`, clean PNG |
| `e850_runC_720p_jc` | Forced `1280x720` 5v5 JC (`340 s`) | PASS | `1,934,644` draws, `DKSH` `0` added, `384` full XXH3 (`frame 10270`), all 3 name-plate markers hit (`frame 10522`), `release -> display 49.5 ms`, **`48 of 48` target blocks (`369.5 ms`)**, clean PNG |

## Physical Switch OLED Stock-Clock Retest Checklist

Test at **stock clocks** (no CPU OC). Preserve existing saves.

1. **Deploy:** Copy `out/switch_op60fps_copy/switch/street12-nx/` to `sdmc:/switch/street12-nx/` (SHA-256 of `street12-nx.nro`: `BD21B518F3AEB0AE5FD81C174B425AEA1EEF9157DE3F2A6DBBB60EA9F5AFDE91`). Note: `street12-nx.toml` currently has `log_level = "info"`, `log_file_writer = true`, and `switch_profile_stacks = true` enabled for capturing retest logs — set them back to `"off"` / `false` / `false` afterward.
2. **CRT bootup screen:** Confirm the 4:3 CRT channel-flip animation (`CH 02` -> `CH 03` `JohnJames29` -> `CH 04` Legal Notice, red LED, crisp text, yellow/red banners, yellow progress bar) renders cleanly with synced TV sound FX, cannot be skipped with `A`/`B`/`+`, and hands off straight into FIFA Street with clean game audio.
3. **Frame pacing & 1% lows:** Play Justin Chan 5v5 + Practice Arena; collect `renut_001.log` + `rex_profile.log` and compare:
   - `RenderThread` XXH3 share vs `e85080b6` (`9.00%` Match 1 / `5.41%` Match 2).
   - `display_sync` anchored (`release -> display > 0`, `banjo_display_sync_no_late_snap` no longer permanently un-anchored vs `14,482`).
   - `deko3d.log` `48 of 48` preloaded render target blocks (`296 MB`).
   - `[audio] keeping XMA kick thread ... priority 0x2D` and clean audio without glitches.
4. **Skill moves:** Test cardinal, diagonal, circular, and flick right-stick skill moves (plus `L`/`R`/`ZL`/`ZR` + RS combos) in Practice Arena and 5v5. Confirm `L+R+ZR` does NOT trigger pairing.
5. **Markers & controls:** Verify Practice Arena keeps Xbox physical gameplay controls across play/pause/re-entry and Select Sides shows Switch Pro Controller diagram + opens pairing applet on entry #1 and re-entry.

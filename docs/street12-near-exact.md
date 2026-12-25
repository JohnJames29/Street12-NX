# Street12-NX: the not-exact forms and their censuses

FIFA Street (2012) on the ultimate base. One row per not-exact form (docs/rebasing-a-port-prompt.md step 6; the base's
docs/off-by-default.md sections 2 and 13): its census numbers per window from this game's own PC runs in gameplay, the
sites when there are any, the verdict, and whether this build has it on. Every form is off until its census here is
clean; a form that can change the picture is the user's decision.

Census scenes (the user's list): Practice Arena, five-a-side matches, World Tour matches, physics-heavy play, replays,
cutscenes, a long session.

The original Street12-NX made no not-exact choice of its own: its generator ran the exact forms, and its Switch build
kept the FPCR mode switches (no CG-13).

| Form | Switch | Census (per window) | Sites | Verdict | In this build |
|---|---|---|---|---|---|
| CG-13, one flush mode | `BLUR_FPCR_ONE_MODE` (ON in the base's Switch build) | denormals in every window of every scene: five-a-side 47 of 47 (at most 426 FPU-mode regions and 98 any-mode cold paths a second, of 240,000-585,000 regions), Practice Arena 39 of 39 (161 and 3), World Tour 41 of 41 (608 and 144); 400,000-680,000 flush-mode switches a second | named in the arena and World Tour runs (out/census_arena_sites.txt, out/census_wt_sites.txt): the regions before vector code whose results go into VMX ops (sub_8270ED88 18-41 %: a float argument only moved and saved; sub_8317FB28 13-16 %: fmadds stored and compared by vcmpgtfp128; sub_8318B910, sub_8317EE18, sub_8292C178, sub_83784730: into vsubfp128 / vmulfp128 / vrefp), the audio DSP's in-place updates (sub_8326BFA0, fnmsubs / stfs among vmaddfp), a stored return value (sub_83194F88) and a distance band select comparing against 750.0 and 500.0 (sub_837BDE78) | harmless: the 360's VMX flushes the values these feed, the rest move, decay or compare against large constants (no division, normalisation or zero test of a denormal found) | ON |
| Near-exact #1 sNaN at float copy stores | `BLUR_NEAR_EXACT` | five-a-side 0, World Tour 0 | - | clear | off until the build that takes the cleared set (BLUR_NX_ONLY) is verified |
| Near-exact #2 NaN into float-to-int | `BLUR_NX_ONLY` | five-a-side 81, World Tour 114 | - | counts: stays off | off |
| Near-exact #17 division by zero, INT_MIN / -1 | `BLUR_NEAR_EXACT` | five-a-side and World Tour: 0 / 0 / 0 | - | clear | off until verified (as #1) |
| Near-exact #41 float compares with NaN | `BLUR_NEAR_EXACT` | five-a-side 31,614, World Tour 66,800 | - | counts: stays off | off |
| Near-exact #42 vector max/min lanes | `BLUR_NX_ONLY` | five-a-side 1,345,226 of 568,720,839 lanes, World Tour 2,857,868 of 395,646,456 | - | counts: stays off | off |
| Near-exact #5 XER[SO] in compares | `BLUR_NEAR_EXACT` | five-a-side 0, World Tour 0 | - | clear | off until verified (as #1) |
| Near-exact #19 traps only log | `BLUR_NEAR_EXACT` | FIFA hits its type 22 debug traps about 200 a second (they log and continue already) | the generated code's `twi 31,r0,22` | to decide with the trap rate | off |
| r1 assumed preserved | `BLUR_NX_R1_ASSUME=1` | not yet run | | | off |
| ABI trust in the copies | `BLUR_LOCALIZE_ABI_TRUST=1` | not yet run | | | off |
| Stack-frame elisions | `BANJO_GEN_*_ELIDE`, `SASRT_HOT_LR_ELIDE` | not yet run (stale-read census build) | | | off |
| -fno-trapping-math | `BANJO_GENERATED_NO_TRAPPING_MATH` | not yet run | | | off |
| Loose loop barriers | `SSASR_NON_EXACT` (`REX_SSASR_LOOSE_BARRIERS`) | not yet run (find_self_loops.py) | | | off |
| NaN signs, loose stack forwarding | `REX_SSASR_NAN_SIGN_FREE`, `REX_SSASR_FWD_LOOSE` | not yet run (guard races) | | | off |
| Relaxed floats | `SSASR_RELAXED_FLOATS` | five-a-side 897,576 of 2,210,935,860 single ops with a non-single input (341,372 within one ulp, 127,843 more); World Tour 667,228 of 1,825,752,039 (283,841 within, 104,739 more); 0 NaN / infinite differences | - | more than one ulp in 14 % of those operations (ssasr-nx: all within one): the user's decision; recommended off | off |
| Float copies' denormal flush | `REX_SSASR_PURE_FLUSH` | five-a-side 12,040, World Tour 6,031 denormal singles through float copies | - | counts: stays off | off |
| LiveOut trimming | the poison race | not yet run | | | exact by construction; race pending |
| Call reloads (exact) | `SSASR_CALL_RELOADS=1` | not yet run | | | off |


## The census runs (PC: the emulated GPU, and Renut for the base's step 6 a lines)

| Run | Scene | Length | Notes |
|---|---|---|---|
| census_5aside (2026-11-28) | five-a-side, Chicago Fire against Chicago Fire at the adidas indoor venue, random sticks with X / A presses (captures: live play from about 165 s with goals, then the Instant Replay tool from the pause menu) | 480 s, 47 report windows | the exact forms' checks all 0 differences: stack forwards 122,123,572 checked; flush-mode flow 3,174,882,423 proven checks; 1,268,263,633 read-only constant loads; the r1 mirror after 4,802,973,492 calls. FPSCR rounding mode written 0 times (fp_sign_ops' condition holds). #32: 31,256 words written by compare-and-swaps, 27,117 by one thread only. Audio: all six channels have sound in every window (FL FR C LFE RL RR) |
| census_arena (2026-11-28) | Practice Arena: dribbling and shots (random sticks, X / A) | 400 s, 39 windows | the checks 0 differences; denormal sites named (out/census_arena_sites.txt) |
| census_wt (2026-11-28) | World Tour, the copied career (out/pc_user_wt from the original's desktop profile): Event Map, Carlisle 4's at the Gym, live play | 420 s, 41 windows | with readback_resolve = full (the court lighting); the checks 0 differences (1,067,456,363 read-only loads, the r1 mirror after 3,505,074,411 calls, 107,651,490 stack forwards); audio all six channels; denormal sites named (out/census_wt_sites.txt) |

| promo_5aside (2026-11-28) | five-a-side on the build with the promotions (395 sites, 66 of them with two or three targets) | 300 s | live play reached (a goal by 285 s); 215,272,465 promoted calls checked against the loaded target: 0 differences; read-only loads, r1 mirror, stack forwards 0 differences; no fault |

| census_renut (2026-11-28) | five-a-side under Renut (D3D12), the base's step 6 a keys: ssasr_renut_host50_census, ssasr_submit_worker, banjo_renut_snapshot_deltas_verify, renut_delta_layout_guard_looks = 32, audio_channel_census, the indirect census (out/indirect_renut_5aside.txt) | 300 s, 29 windows | delta layout guard: 32 clean looks, 616 changed groups, every change marked, retired; snapshot verify: 482,000 draws checked, 0 differ; N18: 480,114 staged draws, 1,612 with a state tag (the frames' first), none narrowed by tag; submit worker: 480,114 deltas staged and finished there, 0 full waits; capture pool 0 made, 43 MB held; stack forwards 75,839,277 checked, 0 differences; r1 mirror 4,584,511,711 calls, 0 differences; generated-code self-checks 0 differences (322 M promoted calls); host50: 0 mark misses in 187 checks; near-exact #1 0, #2 158, #17 0, #41 19,395, #42 8.08 M of 702 M lanes, #3 / #4 / #5 0; ssasr non-exact: denormal singles through float copies 32,452 (j stays off), 965,462 of 1.34 G single ops with a non-single input (i: relaxed floats stay off, the user's word); audio: FL FR C LFE RL RR all filled (speaker config 00010001); CG-13 29 of 29 windows with denormals, as the emulated-GPU runs (the verdict above stands: ON) |

Indirect promotions from the three censuses: app/indirect_promotions.fifadllzf.txt (every promoted site is in fifadllzf;
tools/post_codegen.py takes a list per module).

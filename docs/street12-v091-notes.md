# Street12-NX v0.91.0 Beta Notes

Branch: `v0.91.0` (branched from v0.90.0 `ae918626`).
Target: stable full-speed 720p / 30 FPS with clean audio (`0` underruns) and zero shader/DKSH cache regressions (`379` GLSL / `15,884` `bnx6` DKSH untouched).

## Summary of Priorities (1–6)

1. **Intermittent gameplay stutters and slowdowns (`0981a6ca`, `62056121`, `85034130`):**
   - Cached small `.big` rereads and cut 65k/s frame-limiter spin yields (`0981a6ca`).
   - Fast-cached `texture_tools` lookups and ported Batch A kernel/audio/heap optimizations (`62056121`).
   - Ported Batch B renderer/Deko3D optimizations and replaced `sub_82613E70`'s `256x MaybeYield()` busy-wait with `rex_street12_wait_until(ctx.r29.u64)` in `sdk/src/system/xthread.cpp` (`85034130`).
   - Measured docked `1785 MHz` (`ADIDAS Z5`, 60 s, last 50 s): `29.99–30.00 fps` mean, `1% low` improved from `22.00–23.65 fps` (Step 3A) to `25.08–25.67 fps` (Step 3B), `0.1% low` `24.17–25.56 fps`, longest frame `39.04–41.27 ms` (-3.7 to -6.7 ms), `0` errors, `0` audio underruns.
2. **Automatic controller pairing (`ee211963`):**
   - Mirrored WOTW-NX `PlanControllerSupport` logic in `switch_pairing_plan.h`: `{1, 1, true}` (`enable_single_mode = true`) for attached handheld Joy-Cons in solo/unknown-player scenarios, `{0, 3, false}` when retaining handheld P1 while pairing additional wireless controllers, preserving docked behavior.
   - Verified in handheld logs (`renut_015.log`): `mode=handheld wireless=0 humans=1 min=1 max=1 single=true -> selected npad 32`.
3. **Graphical glitches / magenta spectators (`0c388258`, `cc335154`):**
   - Fixed `128x128` crowd probe resolve write-back (always write tiled) and enabled `street12_fetch_suffix_reuse = true` (`kSuffixCopies = 32`, `align = 4`).
   - Resolved magenta spectators in tested arenas such as `ADIDAS Z5` (`1020 / 1224 / 1428 / 1785 MHz`), though personal testing found remaining spectator and shadow graphical glitches in certain other arenas.
4. **Remaining Advanced loading-screen controller callouts (`26e560f0`):**
   - Added `advanced_diagram()` in `tools/street12_make_glyphs.py` and generated `dist/switch/street12-nx/textures/replace/c5c5aa5b2918104c.advanced.dds` (`131,200` B, SHA-256 `6753ef2cb37e832ceaa310d91c12da31a23dfc31b853490d0788bfc8dc0a7adf`) with leaders for `Tactics` -> D-pad's left arm `((93.5, 205.0), (121.0, 180.5), 9.0)` and `Through Pass / Rush GK` -> `X` `((353.5, 124.0), (319.9, 131.2), 15.0)` (without `Move Player`, which does not appear on Advanced cards).
   - Generalized `Patched` in `app/src/renut_engine/texture_tools.cpp` (`kMaxVariants = 4`) and `ManualVariant` in `app/src/renut_engine/street12_glyphs.cpp` to swap `c5c5aa5b2918104c` between base (`[0]`), `.manual.dds` (`[1]`, manual footer), and `.advanced.dds` (`[2]`, discriminated by `street12_advanced_marker = add92b73bf683862`, the `256x32` `Tactics` callout line texture).
   - Verified via `1280x720` Switch OLED screenshots on `CONTROLS BASIC OFFENCE`, `CONTROLS BASIC DEFENCE` (0 stray leaders), `CONTROLS ADVANCED OFFENCE` (both `Through Pass -> X` and `Tactics -> D-pad left` accurate under `TRICKS` tip), `Customise Controls`, and `In-Game Manual` page 3.
5. **NRO icon and metadata (`db47a0be`):**
   - Added `256x256` NRO icon (`fs12.png`) and bumped NRO metadata version.
6. **CPU clock ladder (`ADIDAS Z5`, 720p / 30 FPS, stock GPU, `1600 MHz` MEM):**
   - `1020 MHz` (handheld, `renut_015.log`, 80 s): `29.71–30.03 fps`, `1% low` `16.23–19.46 fps`, `0.1% low` `14.52–19.37 fps`, longest `51.66–68.92 ms`, `Main XThread` `84.7–88.7%` (saturated), `0` audio underruns.
   - `1224 MHz` (docked, run `016`, 60 s): `29.92–30.02 fps`, `1% low` `19.85–22.62 fps`, `0.1% low` `18.14–22.28 fps`, longest `44.75–55.20 ms`, `Main XThread` `47.5–79.7%`, `0` errors, `0` audio underruns.
   - `1428 MHz` (docked, run `017`, 60 s): `29.99–30.01 fps`, `1% low` `22.97–24.97 fps`, `0.1% low` `22.04–24.77 fps`, longest `40.38–45.30 ms`, `Main XThread` `59.1–70.9%`, `RenderThread` `29.8–31.6%`, GPU mean `8.33–8.73 ms`, `0` errors, `0` audio underruns.
   - `1785 MHz` (docked, run `013`, 60 s): `29.99–30.00 fps`, `1% low` `25.08–25.67 fps`, `0.1% low` `24.17–25.56 fps`, longest `39.04–41.27 ms`, `Main XThread` `60.6–61.8%`, `RenderThread` `26.3–26.8%`, GPU mean `8.26–9.15 ms`, `0` errors, `0` audio underruns.
   - **Recommended CPU clock:** **`1581 MHz`** (`docked_cpu=1581` / `handheld_cpu=1581`, stock GPU, `1600 MHz` MEM) — a **204 MHz** CPU reduction from v0.90.0's `1785 MHz`. Larger arenas run better at `1581 MHz`, while smaller arenas run fine at `1428 MHz` (measured `29.99–30.01 fps`, `0` errors, and `0` audio underruns on `ADIDAS Z5`; even `1224 MHz` achieves `0` underruns with slightly lower `1% low`).

## Known Issues (v0.91.0 Beta)

- v0.91.0 is released as a Beta. Personal testing revealed remaining spectator and shadow graphical glitches in certain arenas, while other arenas render correctly.

## Codegen Preservation & Overlay Notes (`4f64c99b`, `4b73aab4`)

- **Pre-overlay fallback:** Annotated tag `v0.91.0-pre-overlay-fallback` (`d10f22e1`) and `out/packages/v0.91.0-pre-overlay-fallback/` (`renut.nro` `3e67ce1ce44a85d97a96f68958b722fc039078c98be632c4f8c3d5b4309fbd27`, `c5c5aa5b2918104c.advanced.dds` `6753ef2cb37e832ceaa310d91c12da31a23dfc31b853490d0788bfc8dc0a7adf`).
- **Green `+/−` settings & achievements overlay (`4f64c99b`):** Removed old `L+R+Up/Right/Down/Left` (`F3/F4/~/F7`) menu shortcuts in `sdk/src/input/switch/switch_input_driver.cpp`; set `input_menu_combo = "PLUS+MINUS"` and `menu_color = "Green"` in `app/street12_switch_defaults.toml`; put `PLUS+MINUS` first in `app/src/game_menu.cpp`.
- **Codegen-safe `sub_82613E70` timing hook (`4b73aab4`):** Replaced the manual `renut_recomp.171.cpp` edit with `BANJO_RENUT_HOOK_RAW(sub_82613E70)` in `app/src/renut_engine/gpu/d3d/hooks/device.cpp` (`rex_street12_wait_until(deadline)` + `RenutOriginal(0x82613E70u)`), regenerated `app/src/renut_bridge/street12_renut_bridge_renut_fifadllzf_xex.cpp` (`326 hooked functions`), updated generated call/def sites (`renut_recomp.{95,171,350,351}.cpp`), and verified `tools/street12_renut_bridge.py --check` + `tools/direct_calls.py --check` (`11463 direct calls present, 0 still convertible`).

## Web Installer (`STREET12-NX-installer` branch `v0.91.0`, local only)

v0.90.0 release backups remain untouched and nothing is published. Synced on local branch `v0.91.0`:
- Full v0.91.0 Switch NRO (`app/out/switch/renut.nro`): `144,674,096` B, SHA-256 `ffaa6f8d261cbc99caa385e18b0e68908cb69ceb27aac3f80e52d86b28ad4017`.
- Release-shader stripped NRO (`switch/street12-nx/street12-nx.nro`, built with `tools/switch/icon/street12_icon.jpg` and no embedded game GLSL/SPIR-V): `143,240,496` B, SHA-256 `fc2d7b83db04e4359914b55a078757d480972bff3310be54ab413508a71206c5`.
- Added `switch/street12-nx/textures/replace/c5c5aa5b2918104c.advanced.dds` (`131,200` B, SHA-256 `6753ef2cb37e832ceaa310d91c12da31a23dfc31b853490d0788bfc8dc0a7adf`) to `game.json` and `.local/v0.91.0-browser-only` (47 bundle entries).
- Updated recommended clocks in `INSTALL.txt` / `README.md` / `index.html` to `1581 MHz` CPU (noting larger arenas run better at `1581 MHz` while smaller arenas run fine at `1428 MHz`; stock GPU `768`/`384`, `1600 MHz` MEM), marked release as `v0.91.0 Beta`, and documented remaining arena-specific spectator and shadow glitches.
- Shader pack & cache: **no changes needed** (`deko3d_glsl.bin` SHA-256 `37120ab0d4534cee0c5055f7d94be8488eab52a08f5710ef80804a5301a3d600`; `379` GLSL + `15,884` `bnx6` DKSH cache remain compatible).
- **Final hardware & installer validation (2026-12-07, Switch OLED docked, `renut_021*.log`):**
  - Stripped `street12-release-shader.nro` (`fc2d7b83db04e4359914b55a078757d480972bff3310be54ab413508a71206c5`) + external `deko3d_glsl.bin` (`37120ab0d4534cee0c5055f7d94be8488eab52a08f5710ef80804a5301a3d600`): verified `street12_icon.jpg` icon and `0.91.0` metadata in hbmenu; loaded `GLSL package: 379 shaders, 804 KB` and `DKSH cache ... 15884 variants` (`read in 24 ms`), `0` shader/deko3d errors.
  - Verified green `+/−` (`PLUS+MINUS`) overlay (`Settings`, `Achievements` `1 of 34 unlocked`, `15G / 1000G`, `P1–P4 Controls`) and confirmed legacy `L+R+Up/Right/Down/Left` shortcuts do not open overlays.
  - Visually verified `CONTROLS ADVANCED DEFENCE` (`Closed Leg Jockey -> ZL`, `Tactics -> D-pad left`, `Rush GK (Hold Down) -> X`, `0` stray leaders), `CONTROLS ADVANCED OFFENCE`, and `CONTROLS BASIC OFFENCE` loading cards.
  - Verified `ADIDAS Z5` active gameplay (`1428 MHz` CPU, `768 MHz` GPU, `1600 MHz` MEM, `BANJO_RENUT_HOOK_RAW(sub_82613E70)`): `29.96–30.02 fps` (`1% low` `22.12–25.56 fps`, `0.1% low` `20.15–24.92 fps`, longest `40.0–49.7 ms`, GPU `8.59–11.27 ms`), natural spectators, `0` audio underruns, `0` skipped images, `0` non-`ResolvePath` errors; `/config/sys-clk/config.ini` restored (`aabdb953a957b2dd92749ac7ab12bba790617971ce4bd71f729d89a36649d661`).
  - Full standalone browser-only static-site ZIP validation (`.local/v0.91.0-static-site` vs verified 104-file disc): `Edge smoke PASS`, `Standalone browser ZIP read-back PASS: {"verified":153,"size":4873550401,"entries":154}`, `0` forbidden requests.

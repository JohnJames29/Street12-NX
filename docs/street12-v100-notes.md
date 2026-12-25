# FIFA Street (2012) - Street12-NX v1.0.0 Notes

Branch `op-60fps`, code of `a2439bd9` (the build the user confirmed on the Switch OLED: stable 60 fps, stock clocks).
v1.0.0 changes only the name, the version and the logging; `docs/street12-op60fps-validation.md` has the
measurements of the code.

## What changed against `a2439bd9`

- NACP: name `FIFA Street (2012)`, version `1.0.0` (`app/CMakeLists.txt`). The file is still `street12-nx.nro`.
- `app/street12_switch.toml`: `log_level = "warn"`, `log_file_writer = true`, `switch_profile_stacks = false` (it was
  `log_level = "off"`). Test tomls keep `info` (`tools/make_street12_tomls.py`).
- `sdk/src/ui/switch_perf.cpp`: `rex_profile.log` and its counters only at `info` and below, or with
  `switch_profile_stacks`. At `warn` they used to run too (568 KB in 400 s); the log itself was 43 KB in 400 s.

## Public NRO

Built with `-DBANJO_RENUT_RELEASE_SHADERS=ON`, as v0.91.0's was: it holds no translated game shader. The player's own
disc gives `deko3d_glsl.bin` and `deko3d_shaders.bin` through the web installer.

- `street12-nx.nro`: 119,692,592 B, SHA-256 `3eb61710f4a4e187039dbb7303d3f54f8a46d95fa8d627f0813b3352afba0e14`.
- The build tested on the OLED (`0e423936...`, 121,269,552 B) has the same game code and profile, with the shaders built in.
- `pgo_profile_check.py` 0 / 0; `fixed_ctx_check.py` 109,957 functions, 0 / 0.

## Web installer

- Shader tools of this renderer: `uam110-sw8-bnx7`, 379 GLSL texts, 8,028 variants. `renut_hlsl.wasm` and `uam.wasm`
  rebuilt from this source (emsdk 6.0.11); the GLSL passes are `tools/`'s, with `glsl_pass_exclude.txt` and
  `twinsel_shaders.txt`.
- The variant list: 7,900 of the 7,901 records of the OLED build's cache, and 128 more that the shipped settings can ask
  for. It needs `tools/deko3d_variant_cache.py --raw-inputs pipeline_list.bin`: without it 165 raw vertex input variants
  were missing and the first match compiled 70 shaders.
- 378 of 379 texts equal the native tools' bit for bit, and so does every program there is a native copy of (7,876). `ps_45CAA0A4813DE5FA`'s native copy
  was the hand-kept one of 2026-11-28 (docs/street12-renut.md); the installer translates it with the current tools. No
  pipeline of the shipped `pipeline_list.bin` uses it.
- New in the bundle: `pipeline_list.bin`, `deko3d_targets.txt`, `49d1a59ed6fe3db0.dds`, three licences.

## Forwarder

The game needs 4 CPU cores and a 39-bit address space. Sphaira's "Install Forwarder" has both options, CPU Cores
"4 (Advanced)" and Address Space "39-bit"; its defaults are 3 cores and 36-bit.

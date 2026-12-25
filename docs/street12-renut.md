# Street12-NX: Renut at FIFA Street's Direct3D (XDK 2.0.20764)

The base's Renut is bound to Beautiful Katamari (XDK 2.0.5632, docs/katamari-notes.md). FIFA Street's Direct3D is
XDK 2.0.20764 and lives in the game module fifadllzf.xex.dll (the launcher default.xex has its own copy for its screens).
No other port on this PC has a generated tree at a near XDK, so the fuzzy matchers that need a reference tree could
not run: every function and field below was read in FIFA's own code, with tools/street12_d3d_find.py (callers,
callees, kernel imports, device displacements, argument registers).

## How the hooks reach a module

The base's hooks define the strong `sub_X` that replaces the generated weak one, which works only for the main
module. FIFA's Direct3D is in a DLL on the PC and in a relocatable object whose hidden symbols are made local on the
Switch. In this port's registry form (src/renut_engine/gpu/banjo_renut_select.h):

- BANJO_RENUT_HOOK / _RAW register their host thunk under the guest address (street12_renut_hooks.cpp);
- each module's bridge (src/renut_bridge/street12_renut_bridge_<target>.cpp, written by tools/street12_renut_bridge.py
  from the hook list) defines the strong `sub_X` of its hooked functions: on the first call it asks
  `Street12RenutHookLookup` (an export of the executable on the PC, a symbol on the Switch) and then calls the thunk
  while Renut draws, the game's original `__imp__sub_X` otherwise;
- tools/direct_calls.py reads src/, so calls of hooked functions keep going through `sub_X`.

Guest functions Renut calls by address (XMemFree 826C31B8, GetCurrentThreadId 8272C130) go through the function
table (src/street12_guest_calls.h), as the module is no symbol of the executable.

## The hooks

tools/renut_hook_map_street12.txt (one line per hook, with its evidence) and out/street12_state_hooks.json (the 222
render- and sampler-state setters and getters, from the state tables 0x83C75140 / 0x83C75600, index order checked
against the defaults); tools/renut_hook_remap_street12.py rewrote the hook lines: 320 moved, 4 newly bound (Katamari
had none: D3DDevice_BlockOnFence 827137E0, D3DResource_GetDevice 82705858, D3DArrayTexture_LockRect 82702AD0,
BeginIndexedVertices 8271BED0 raw), 3 left unregistered (Present: FIFA's game swaps itself; DrawIndexedTessellated-
Vertices: not in FIFA's image; SetTexture_Inline: FIFA's wrappers call the hooked SetTexture).

The method: kernel imports anchor the device code (VdSwap: Swap 8270FDC0; VdInitializeRingBuffer:
SetRingBufferParameters 82714E70; VdShutdownEngines: Uninitialize 82716B28; the device init 82716F70 calls
XenonGpu_Initialize 82717CF0, InitializePresentationParameters 82716CF0, InitializeApiState 82716330 in Katamari's
order); the XDK keeps its functions' order inside each object file, so runs of FIFA functions line up with Katamari's
(0x82701040-0x82703008: the texture and surface object, every size within a few instructions of Katamari's and Poker
Smash's); KickOff 82714AF0 is every ring writer's overflow call (114 callers); the draws write DRAW_INDX (0x2200).

### Argument forms (each FIFA function's argument registers against its handler)

All match but these:
- D3D_LockResource keeps the first release's unused second argument (r4 = 0 from the buffer locks), and
  D3D_LockSurface / D3D_Lock2DSurface take one more argument that FIFA passes through to it: the base's ilomilo-nx forms
  (XDK 2.0.20209) fit (LockResource_unused_hook, D3D_LockSurface_unused_hook, D3D_Lock2DSurface_unused_hook).
- Extra arguments Renut ignores: CDevice::BlockOnFence's (type, no_kick in r7), SetTexture's fetch-constant tag bit
  (Renut derives it from the sampler), SetStreamSource's PendingMask3.
- D3DDevice_SetGammaRamp / SetPWLGamma take (device, flags, ramp): the base's flags forms.
- BeginTiling / EndTiling keep Katamari's full forms (flags, count, rects, clear colour, ClearZ f1, stencil r9).

## The device layout

The public device (0 .. 10863) is the same: FIFA's XenonGpu_Initialize writes every register power-on value Renut
writes at the same offsets (0x28BC, 0x29D4, 0x2A14, ClipControl, ModeControl, ...), the fetch constants are at
0x480 / 0x6F0, and the render-state setters write the same packet words (ZFunc / ZEnable: DepthControl 0x2934).
Above it, FIFA's private CDevice moves by zones (tools/renut_device_offsets_street12.py rewrote 176 lines of Renut):

| Katamari | FIFA | Evidence |
|---|---|---|
| 10880..10943 | +128 | build qword 11008, owner thread 11016, title flag 11020 (device init 827169E8); ScreenExtentQueryMode 11044 (82703298); GPR allocation 11048 (82709090); Flags 11068 (no-hardware 0x80: CreateDevice, Uninitialize) |
| 11812 / 11816 / 11824 | 12216 / 12224 / 12240 | VertexDeclaration (SetVertexDeclaration 82708EC8), the {0, -1} qword (XenonGpu_Initialize), the declaration's stream strides (SetStreamSource, BeginVertices) |
| 11840..11915 | +416 | blend state 12256 and flags 12260, scissor enable 12264, ColorWriteEnable 12268.., ZEnable 12284, StencilEnable 12288, point sprite / size 12292..12308 (the state setters and getters) |
| 11916 / 11994 | 10864 / 10890 | MaxAnisotropy and the Z filter bits: FIFA keeps them in the public m_MaxAnisotropy / m_ZFilter (sampler setters 9-12) |
| 11942..11993 | +390 | MaxMipLevel 12332, MinMipLevel 12358 (sampler setters 8 / 13) |
| 12020 | 12384 | HighPrecisionBlend[4] (render states 77-80) |
| 12179..13180 | +360 | the device's own declaration 12544 (InitializeApiState: 5 / 1), 0x3088 12784 (8270A878), IndexBuffer 12788 (SetIndices 827001B8), targets 12792, depth 12808, streams 12812, strides 12880, textures 12896, viewport 13000 (D3D_SetViewport 82700638), scissor 13028 (SetScissorRect 826FFEA0), shaders 13044 / 13048, predication 13060..13068, tiling 13072..13540 (BeginTiling 82710C68) |
| 13184..13216 | +368 | the tiling clear colour 13552 (16 aligned for lvx128), ClearZ 13568, stencil 13572 (BeginTiling); InKickOff 13584 (KickOff) |
| 13428 | 13828 | VerticesRingEnd (BeginVertices 8271B9C8, DrawVerticesUP 8271BE88) |
| 13476..14999 | +412 | CommandBuffer 13904 (the ring functions), the presentation copy 13932 and front format 13996 (InitializePresentationParameters), PresentInterval 13984 (render state 94), scaler 14112 (827220C0), auto surfaces 15212..15220, critical sections 15332 / 15360 (device init), gamma ramp 15392 (SetGammaRamp) |
| 16536..16704 | +416 | SwapCount 16952 (Swap), gamma update flags 17100, SideBuffer 17120 (device init) |
| 21508 | 21924 | the swap's callback object (Swap, 82713250) |
| 21516..21564 | +420 | display mode 21936..21948 (VdQueryVideoMode's), the -1 words 21952 / 21956, perf frequency 21980 / 21984 |
| 21672.. / 22244.. | +2104 | the 41 -1 words 23776 (82723080); the gamma pending copy 24348 / 24352 |
| 22264 | 24376 | BehaviorFlags (CreateDevice) |
| size 0x5700 | 0x6080 | CreateDevice allocates 24704 bytes, 128 aligned |

The declarations keep N&B's layout (a 52-byte header, elements from +52; FIFA's FVF builder 82706DC8 writes the same
0x2A23B9 element word Renut does), so Renut's own default declaration moves as one block (+360).

## Guest data

| What | Katamari | FIFA | Evidence |
|---|---|---|---|
| XDK build qword | 0x82AD93F8 | 0x83C75758 | 0x00020000511C4000 (2.0.20764), the device init copies it to +11008 |
| VdGlobalDevice's import record | 0x82000750 | 0x8230086C | 0xFFCAE000 after the load (0x82300868: VdGlobalXamDevice) |
| D3DCAPS9 | 0x820FC1F8 | 0x82317840 | GetDeviceCaps 827031E8 copies 304 bytes |
| full viewport | 0x820FAEB4 | 0x823177C8 | {0, 0, 0xFFFF, 0xFFFF, 0.0, 1.0}; BeginTiling, SetSurfaceInfo |
| XPhysicalAlloc's no-large-pages flag | 0x8315DFE0 | 0x83D85A74 | XPhysicalAlloc 8272BB38 |
| format table | 0x820FA9D0 | 0x823176D8 | Lock2DSurface: bits per pixel in each word's low byte |
| HiZ owner | 0x8315E830 | 0x83D841E8 | D3DResource_Destroy 82706388 |
| render / sampler state tables | 0x82AD8E48 / 0x82AD9308 | 0x83C75140 / 0x83C75600 | 101 / 20 records |
| XMemFree / GetCurrentThreadId | sub_824CAB98 / sub_824C1C10 | sub_826C31B8 / sub_8272C130 | through the function table |

## Differences from Katamari to watch in the first runs

- InitializePresentationParameters: FIFA can create an automatic front buffer (a texture, +15216); Renut's
  version reports one as unsupported. FIFA's game passes its own front buffer to Swap.
- InitializeApiState: FIFA builds the device's default declaration with 8270A878 (SetFVF's builder) where Renut writes
  N&B's fixed one; both are the same layout.
- The launcher's own Direct3D (default.xex, its loading screens) is not hooked yet: it runs its own code against the
  device it creates. Its functions are the same XDK's: they can be found by exact signature from FIFA's.

## First PC runs with Renut (2026-11-28, D3D12 back end)

- The launcher creates no device: FIFA's game module makes both its devices (type 1 and the no-hardware type 2)
  through the hooks, and Renut draws the whole front end and a five-a-side match. The generated-code self-checks stay
  at 0 differences under Renut (233 million promoted indirect calls checked in the first run).
- Shaders: the launcher's image holds 15 containers, the game module none (FIFA's shaders are in its archives): the
  first runs captured 364 (shader_capture/), added to out/renut_shader_dump with the 15. 379 in the cache; later runs
  through the menus and a match captured no more. All 379 compile with uam for the Switch.
- Fixed on the way:
  - occlusion query batches (resource type 12): FIFA's GetData (82703DA0) waited for the GPU's sample counts, which
    Renut never writes, and the match's loading hung (found with cdb stacks of the hung run: FIFA's RenderThread
    spinning in 82703DA0, the main thread waiting for its critical section). Answered as the SDK's EVENT_WRITE_ZPD
    does (AnswerOcclusionQueryBatch, d3d/hooks/state.cpp), then FIFA's own lock: every query reads 0 samples, as on the
    emulated GPU.
  - Renut's record heap (64 MiB at device creation) left the match's textures no guest physical memory; FIFA's records
    peak at 0.5 MiB: street12_renut_record_heap_mb, FIFA's default 8 (src/street12_game.h).
  - the snapshot's size: FIFA's Predication ends at +13064 (an 8-byte last chunk command_buffers.cpp has no loads for):
    +13080.
- The crowd (resolved): under the first Renut builds each spectator was one colour (its shirt tint) from head to foot.
  RenderDoc showed the clothing atlas decoding right and the vertex shader reading constants by a computed index; the
  cause was the DirectX Shader Compiler: v1.9.2609 (the newest release, taken first) compiled that vertex shader wrong.
  With v1.8.2407 (dxc_2024_07_31: the base's own, its committed headers identical) the spectators have skin, hair and
  their clothes, as on the emulated GPU. v1.9 also made a host geometry shader (rectangle_list_gs) copy its whole
  input arrays, past the Switch GPU's 255 registers (uam: register allocation failed).
- One game shader, ps_45CAA0A4813DE5FA, defeats SPIRV-Cross on v1.8's SPIR-V ("Maximum compilation loops detected",
  the original project's copy and Khronos' vulkan-sdk-1.4.363.0 alike); its GLSL and DKSH in out/deko3d_shaders are
  v1.9's translation of the same XenosRecomp HLSL (the HLSL does not depend on DXC), kept there: a clean shader run
  drops it (378 of 379), so copy it back (out/keep/ps_45CAA0A4813DE5FA, README there) or translate it with DXC v1.9 alone.

## The Switch build in Ryujinx (2026-11-28)

The NRO (all three modules linked in) boots in Ryujinx, runs the front end at 60 fps and plays a five-a-side match at
about 55 fps, no draw dropped (out/emu_runs/ryu3). The picture matches the PC's but for one thing:

- Open: the crowd. On deko3d each spectator is one flat colour, and which colour changes from run to run with the same
  NRO and shaders: black silhouettes (ryu3, ryu8, ryu11), green (ryu5), purple and pink (ryu9), some spectators right
  and others flat (ryu7). The PC draws them right on D3D12 and on Renut's Vulkan back end (the same DXC v1.8 SPIR-V the
  deko3d chain starts from), so the fault is in the deko3d-only steps (SPIR-V -> GLSL with the address window, the
  glsl_opt passes, uam) or in Ryujinx itself. What the experiments settled (2026-11-28, out/emu_runs/ryu4..ryu13):
  - The shader: vs_497EB3E49500EA95 / ps_D2CD0150F515F3C7 (draw log; Ryujinx capture: blend off, RGB only, one
    spectator per draw in the replay). It has no vertex inputs: five fetches by address through g_DkAddressWindow, the
    fifth (SharedConstants.bound_fetch[4], g_UboShared.v[70]) a per-spectator record read at floor((vertex + 0.5) /
    c146.x); pixel = tex.rgb * TEXCOORD1.rgb * ((COLOR0.rgb - 1) * tex.a + 1).
  - Not the cause: the clothing atlases (every mip of the seven 512x512 BC2 textures holds the greyscale atlas,
    tools/rdc_mips.py), the UVs (each draw's TEXCOORD0 covers its whole atlas cell, tools/rdc_vsout_range.py), the
    constants (c145 = 1, c146 = 1050 = the draw's vertex count, c164+ the tints, c255 = 3 64 0.5 2/255: tools/
    rdc_consts.py), pushed constants (banjo_deko3d_push_constants = false: still flat), the fetch cache
    (banjo_renut_fetch_cache = false: still black), the skinning passes alone (bonerow only rewrites the reads past
    register 255; without bonerow, bonesel, skinonce and aw4 the colours change but stay flat), float precision (a 1/512
    nudge of the index truncations: still flat), the bound-fetch bookkeeping (draw.cpp 12779: a changed entry is marked).
  - The fault: TEXCOORD1 (the fifth fetch * c255.w * sqrt|c145.x|) is one constant for every vertex of every spectator
    in a frame (0.188 0.086 0.675 in ryu10); on the PC it varies per spectator (1.03..1.73, 0.26..0.67, 0.89..1.93). The
    crowd's stream (the [streamdump] of ryu13: stride 12, endian 2, its third word 0x20/0x21/0x30) moves its base by one
    12-byte record per spectator draw. So the per-spectator record the address window returns is the wrong one, the
    same for every draw, and its contents depend on the run: the fetch copy of that record, its slot offset, or the
    window's binding as Ryujinx brings it up to date.
  - Raw (unoptimized) GLSL for the skinned vertex shaders breaks the pitch's geometry in Ryujinx (ryu6): the deko3d
    path needs its passes; the crowd's fault is not one of them.
  Next: the console first (Ryujinx may be the cause: the colours change from run to run); then a [fetchdump] of the
  fifth fetch per draw (slot, size, guest words; draw.cpp UploadVertexFetchData, banjo_renut_diag_stream_dump_vs), set
  against the record the shader reads (the slot's offset + floor((v + 0.5) / 1050) * 12 + element offset).
- Seen once in 13 runs (ryu12_whitestall): the game stayed on the white screen before PRESS START (frames presenting,
  the input script pressing); the other runs passed it within seconds. Watch for it on the console.

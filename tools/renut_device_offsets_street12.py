#!/usr/bin/env python3
"""street12-nx (2026-11-28): rewrites Renut's Direct3D device offsets and guest data addresses from Beautiful Katamari's
(XDK 2.0.5632, the base's form) to FIFA Street's (fifadllzf.xex.dll, XDK 2.0.20764). docs/street12-renut.md has the
evidence for every pair: each was read in FIFA's own D3D functions (tools/renut_hook_map_street12.txt names them).

The public device (0 .. 10863: ring, state calls, fetch constants, register packets) is the same: FIFA's
XenonGpu_Initialize writes every power-on value Renut writes at the same offsets, its state setters the same packet
words. Above it, FIFA's private CDevice moves by zones, with explicit pairs where fields were moved or inserted.

Sites: every decimal 10864..24703 or hex 0x2A70..0x607F literal in Renut's code (not comments), as tools/
renut_offset_sites.py lists them from 10944. A literal that is no device offset (masks, sizes, timings, the delta
code's chunk start 10880 and draw.h's public 0x2A80 boundary) is left alone (NOT_OFFSETS, SKIP). Lines already
carrying `street12-nx:` are skipped, so the tool runs once.

  python -I tools/renut_device_offsets_street12.py [--dry-run]
"""
import argparse
import os
import re

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GPU = os.path.join(ROOT, 'app', 'src', 'renut_engine', 'gpu')
NUM = re.compile(r'(?<![0-9A-Za-z_.])(0x[0-9A-Fa-f]+|\d+)((?:u|U)?)(?![0-9A-Za-z_.])')

# Katamari -> FIFA, explicit (checked one by one).
EXPLICIT = {
    11764: 12168,   # kStateTagChunks start: 48 before the vertex declaration, as in Katamari
    11768: 12172,   # draw.h: the unread private words end 44 before the vertex declaration
    11775: 12159,   # queued.cpp's text: the last unread private byte
    11776: 12160,   # the delta code's last 64-byte chunk boundary before the vertex declaration (FIFA 12216)
    11812: 12216,   # VertexDeclaration: SetVertexDeclaration 82708EC8 stores +12216
    11816: 12224,   # XenonGpu_Initialize's qword {0, -1}: 82717CF0 std at +12224
    11824: 12240,   # the stream strides of the declaration (u8[16]): SetStreamSource / BeginVertices read +12240
    11916: 10864,   # MaxAnisotropy[26]: FIFA keeps it in the public m_MaxAnisotropy (sampler setter 9: stb +10864)
    11994: 10890,   # the Z filter bits [26]: FIFA's public m_ZFilter (sampler setters 10-12: stb +10890)
    12020: 12384,   # HighPrecisionBlend[4]: render states 77-80 store +12384..+12396
    12024: 12388,   # draw.h: the private render state ends after HighPrecisionBlend[0], as in Katamari
    13428: 13828,   # VerticesRingEnd: BeginVertices / DrawVerticesUP 8271BE88 (ring = +13828)
    21508: 21924,   # the swap's callback object (Swap, the immediate fence path): +21924
    22264: 24376,   # BehaviorFlags: Direct3D_CreateDevice stores +24376
    0x5700: 0x6080,  # kDeviceAllocSize: Direct3D_CreateDevice allocates 24704 bytes, 128 aligned
}
# Katamari -> FIFA by zone (inclusive bounds, Katamari offsets), each anchored by FIFA fields at both ends.
ZONES = [
    (10880, 10943, 128),    # build qword 11008, owner thread 11016, title flag 11020, fence word 11024, FenceTag 11036,
                            # ScreenExtentQueryMode 11044, GPR allocation 11048, SwapFenceTag 11056, predication 11060/4,
                            # Flags 11068..11071 (device init 827169E8, SetScreenExtentQueryMode 82703298, 82709090)
    (11840, 11915, 416),    # blend state 12256, blend flags 12260, scissor enable 12264, ColorWriteEnable 12268..,
                            # ZEnable 12284, StencilEnable 12288, point sprite / size 12292..12308 (the state setters)
    (11942, 11993, 390),    # MaxMipLevel 12332, MinMipLevel 12358 (sampler setters 8 / 13)
    (12179, 13180, 360),    # the device's own declaration 12544, 0x3088 12784, IndexBuffer 12788, targets 12792,
                            # depth 12808, streams, textures, viewport 13000, scissor 13028, shaders 13044 / 13048,
                            # predication 13060..13068, tiling 13072..13540 (BeginTiling 82710C68, InitializeApiState)
    (13184, 13216, 368),    # tiling clear colour 13552 (16 aligned), ClearZ 13568, stencil 13572, InKickOff 13584
    (13476, 14999, 412),    # exports 13888.., CommandBuffer 13904, the presentation copy 13932, PresentInterval 13984,
                            # front format 13996, scaler 14112, auto surfaces 15212..15220, ring allocator 15300..,
                            # PresentFenceTag 15328, critical sections 15332 / 15360, gamma ramp 15392
    (16536, 16704, 416),    # SwapCount 16952, gamma update flags 17100, 17104, SideBuffer 17120
    (21516, 21564, 420),    # display mode 21936..21948, the -1 words 21952 / 21956, perf frequency 21980 / 21984
    (21672, 21835, 2104),   # the 41 -1 words at 23776 (82723080)
    (22244, 22255, 2104),   # the gamma pending copy 24348 / 24352 (SetGammaRamp 82700420)
]
NOT_OFFSETS = {0x3C00, 0x3FFF, 0x4000, 0x2B00, 15000, 16383, 16384, 20000, 21119}
SKIP_FILES = {'banjo_renut_tuning.cpp', 'render/pipeline.cpp', 'render/surfaces.cpp', 'backend/delta_layout_guard.h',
              'banjo_renut_record.cpp'}
# The delta code's chunk start (10880, the first chunk past m_MiscPacket: public) and draw.h's public boundary.
KEEP_VALUE_IN = {('backend/queued.cpp', 10880), ('render/draw.cpp', 10880), ('render/draw.h', 10880)}
# Lines left whole: Renut's own struct split (pad_2AA4, the public names up to 0x2AA4), the public m_ZFilter's assert,
# and a help string quoting SA2's offsets.
KEEP_LINES = ('pad_2AA4[', 'm_ZFilter) ==', 'SA2 11008')

# Katamari -> FIFA guest data (docs/street12-renut.md "Guest data").
DATA = {
    0x82AD93F8: 0x83C75758,  # the XDK build qword (0x00020000511C4000: 2.0.20764), device init 827169E8
    0x82000750: 0x8230086C,  # VdGlobalDevice's import record (0xFFCAE000 after the load), fifadllzf's
    0x820FC1F8: 0x82317840,  # D3DCAPS9, GetDeviceCaps 827031E8 copies 304 bytes
    0x820FAEB4: 0x823177C8,  # the full viewport {0, 0, 0xFFFF, 0xFFFF, 0.0, 1.0} (BeginTiling, SetSurfaceInfo)
    0x8315DFE0: 0x83D85A74,  # XPhysicalAlloc's no-large-pages flag (XPhysicalAlloc 8272BB38)
    0x820FA9D0: 0x823176D8,  # the format table (Lock2DSurface: bits per pixel in each word's low byte)
    0x8315E830: 0x83D841E8,  # the HiZ owner (D3DResource_Destroy 82706388)
    0x82AD8E48: 0x83C75140,  # the render state table (101 records)
    0x82AD9308: 0x83C75600,  # the sampler state table (20 records)
}


def fifa_offset(v):
    if v in EXPLICIT:
        return EXPLICIT[v]
    for lo, hi, d in ZONES:
        if lo <= v <= hi:
            return v + d
    return None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--dry-run', action='store_true')
    a = ap.parse_args()
    changed_files = 0
    for dirpath, _, files in os.walk(GPU):
        for name in sorted(files):
            if not name.endswith(('.cpp', '.h', '.inc')):
                continue
            path = os.path.join(dirpath, name)
            rel = os.path.relpath(path, GPU).replace('\\', '/')
            if rel in SKIP_FILES or name in SKIP_FILES:
                continue
            lines = open(path, encoding='utf-8', newline='').read().split('\n')
            out, dirty = [], False
            for i, line in enumerate(lines, 1):
                if 'street12-nx:' in line or any(k in line for k in KEEP_LINES):
                    out.append(line)
                    continue
                code, sep, comment = line.partition('//')
                if not code.strip() or code.lstrip().startswith(('*', '/*', '#include')):
                    out.append(line)
                    continue
                notes = []

                def repl(m):
                    text, suffix = m.group(1), m.group(2)
                    v = int(text, 16) if text.lower().startswith('0x') else int(text)
                    if v in DATA:
                        new = DATA[v]
                    elif 10864 <= v < 24704 and v not in NOT_OFFSETS and (rel, v) not in KEEP_VALUE_IN:
                        new = fifa_offset(v)
                        if new is None:
                            notes.append('?%s' % text)
                            return m.group(0)
                    else:
                        return m.group(0)
                    shown = ('0x%X' % new) if text.lower().startswith('0x') else str(new)
                    notes.append('%s->%s' % (text, shown))
                    return shown + suffix

                new_code = NUM.sub(repl, code)
                if notes and new_code != code:
                    note = 'street12-nx: ' + ', '.join(n for n in notes if not n.startswith('?'))
                    unknown = [n[1:] for n in notes if n.startswith('?')]
                    if unknown:
                        note += ' (left: %s)' % ', '.join(unknown)
                    new_line = new_code + sep + comment
                    new_line = new_line.rstrip() + ('  // ' if not sep else '; ') + note if sep else new_code.rstrip() + '  // ' + note
                    print('%s:%d: %s' % (rel, i, note))
                    out.append(new_line)
                    dirty = True
                else:
                    if [n for n in notes if n.startswith('?')]:
                        print('%s:%d: UNMAPPED %s | %s' % (rel, i, ' '.join(notes), code.strip()[:100]))
                    out.append(line)
            if dirty:
                changed_files += 1
                if not a.dry_run:
                    open(path, 'w', encoding='utf-8', newline='').write('\n'.join(out))
    print('%d files %s' % (changed_files, 'would change' if a.dry_run else 'changed'))


if __name__ == '__main__':
    main()

#!/usr/bin/env python3
"""street12-nx (2026-11-28): code addresses STORED in a module's data (vtables, callback tables) that no translated
function starts at: pointer_fixpoint.py's first pass for any module's image (that tool regenerates one flat tree of
default.xex, so it cannot take FIFA Street's fifadllzf.xex.dll). Each such address is a function reached only through
the pointer: the first call stops the game with "Call to invalid or unregistered function" (FIFA's first PC boot:
0x82611FC0, a vtable thunk `mr r3,r4; b 0x82697A60`).

A word of .rdata / .data is a candidate when its value is 4-aligned and in .text, is not a registered function start
(<gen>/<project>_init.cpp), the word before it is a terminator (b, blr, bctr) or padding, and its own word is not
padding. Prints `0xADDR = { }   # stored at ...` lines for the module's funcs toml; the count goes to stderr.

  python -I tools/street12_data_ptrs.py --image out/renut_image.fifadllzf.xex.bin --base 82300000 \
      --gen app/generated/fifadllzf
"""
import argparse
import glob
import os
import re
import struct
import sys


def sections(d):
    lfanew = struct.unpack_from('<I', d, 0x3C)[0]
    n = struct.unpack_from('<H', d, lfanew + 6)[0]
    opt = struct.unpack_from('<H', d, lfanew + 20)[0]
    out = {}
    for i in range(n):
        name, vs, va = struct.unpack_from('<8sII', d, lfanew + 24 + opt + i * 40)
        out[name.rstrip(b'\0').decode()] = (va, vs)
    return out


def is_term(x):
    op = x >> 26
    if op == 18 and (x & 1) == 0:
        return True  # b / ba
    if op == 19 and ((x >> 1) & 0x3FF) in (16, 528) and ((x >> 21) & 0x14) == 0x14 and (x & 1) == 0:
        return True  # blr / bctr, unconditional
    return x == 0


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--image', required=True)
    ap.add_argument('--base', required=True)
    ap.add_argument('--gen', required=True)
    a = ap.parse_args()
    base = int(a.base, 16)
    d = open(a.image, 'rb').read()
    secs = sections(d)
    tva, tvs = secs['.text']
    t_lo, t_hi = base + tva, base + tva + tvs
    registered = set()
    for path in glob.glob(os.path.join(a.gen, '*_init.cpp')):
        registered.update(int(m, 16) for m in re.findall(r'\{\s*0x([0-9A-Fa-f]{8}),\s*\w+', open(path, encoding='utf-8',
                                                                                                errors='replace').read()))
    word = lambda addr: struct.unpack_from('>I', d, addr - base)[0]
    found = {}
    for name in ('.rdata', '.data'):
        if name not in secs:
            continue
        va, vs = secs[name]
        for off in range(va, va + vs - 3, 4):
            v = struct.unpack_from('>I', d, off)[0]
            if not (t_lo <= v < t_hi) or v & 3 or v in registered:
                continue
            if not is_term(word(v - 4)) or word(v) == 0:
                continue
            found.setdefault(v, []).append(base + off)
    for v in sorted(found):
        at = found[v]
        print('0x%08X = { }  # stored at %s%s' % (v, ', '.join('0x%08X' % x for x in at[:3]),
                                                 ' (+%d more)' % (len(at) - 3) if len(at) > 3 else ''))
    print('street12_data_ptrs: %d candidates (%d functions registered)' % (len(found), len(registered)), file=sys.stderr)


if __name__ == '__main__':
    main()

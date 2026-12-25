#!/usr/bin/env python3
"""street12-nx (2026-11-28): Renut's hooks placed in FIFA Street's fifadllzf.xex.dll (XDK 2.0.20764) by the Direct3D
library's link ORDER, which the two XDKs keep (docs/street12-ultimate-notes.md, "Renut at XDK 2.0.20764").

Katamari's 2.0.5632 table (tools/xdk_2.0.5632_renut_sigs.json) gives every bound hook's address and instruction
count. Anchors are hooks already placed in FIFA (the state tables' map, out/street12_state_hooks.json, and the
signature leads that agree with it). For every other hook, its FIFA address is predicted from the nearest anchors
below and above (Katamari address + the interpolated offset), snapped to the nearest FIFA function start, and judged
by the instruction counts of the two functions. A prediction is a lead to read, not a place.

  python -I tools/street12_d3d_align.py --gen app/generated/fifadllzf --base 82300000 \
      --anchors out/street12_state_hooks.json [--leads out/sigmatch_6534_fifadllzf.txt] [--out out/align.tsv]
"""
import argparse
import bisect
import json
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import xdk_sigmatch  # noqa: E402  (sizes(gen): instruction counts per generated function)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--gen', required=True)
    ap.add_argument('--base', default='82300000')
    ap.add_argument('--table', default=os.path.join(os.path.dirname(os.path.abspath(__file__)), 'xdk_2.0.5632_renut_sigs.json'))
    ap.add_argument('--anchors', required=True, help='JSON {katamari_addr: {"new": fifa_addr}}')
    ap.add_argument('--leads', help='xdk_sigmatch find output of the same table (names with an address lead)')
    ap.add_argument('--out')
    a = ap.parse_args()
    xdk_sigmatch.IMAGE_BASE = int(a.base, 16)
    table = json.load(open(a.table, encoding='utf-8'))
    sizes = xdk_sigmatch.sizes(a.gen)  # {addr: instruction count}
    starts = sorted(sizes)
    anchors = {int(k, 16): int(v['new'], 16) for k, v in json.load(open(a.anchors, encoding='utf-8')).items()}
    if a.leads:
        for line in open(a.leads, encoding='utf-8', errors='replace'):
            m = re.match(r'^(\w+)\s+([0-9A-F]{8})\s+\(a lead', line)
            if m and m.group(1) in table:
                anchors.setdefault(int(table[m.group(1)]['address'], 16), int(m.group(2), 16))
    keys = sorted(anchors)
    rows = []
    for name, e in sorted(table.items(), key=lambda kv: int(kv[1]['address'], 16)):
        k = int(e['address'], 16)
        if k in anchors:
            fifa, how = anchors[k], 'anchor'
        else:
            i = bisect.bisect_left(keys, k)
            lo = keys[i - 1] if i > 0 else None
            hi = keys[i] if i < len(keys) else None
            if lo is None or hi is None:
                off = anchors[lo if hi is None else hi] - (lo if hi is None else hi)
            else:
                d_lo, d_hi = anchors[lo] - lo, anchors[hi] - hi
                off = d_lo + (d_hi - d_lo) * (k - lo) // max(1, hi - lo)
            pred = k + off
            j = bisect.bisect_left(starts, pred)
            cands = [s for s in starts[max(0, j - 2):j + 2]]
            fifa = min(cands, key=lambda s: abs(s - pred)) if cands else 0
            how = 'predicted %+d' % (fifa - pred)
        n_fifa = sizes.get(fifa, 0)
        rows.append((name, k, e['instructions'], fifa, n_fifa, how))
    out = open(a.out, 'w', encoding='utf-8') if a.out else sys.stdout
    for name, k, nk, f, nf, how in rows:
        flag = '' if how == 'anchor' else ('SAME-SIZE' if nk == nf else ('close' if abs(nk - nf) <= max(2, nk // 10) else 'DIFF'))
        print('%-48s %08X %4d  ->  %08X %4d  %-16s %s' % (name, k, nk, f, nf, how, flag), file=out)


if __name__ == '__main__':
    main()

#!/usr/bin/env python3
"""street12-nx (2026-11-28): moves Renut's hooks from Beautiful Katamari's addresses (the base's form) to FIFA Street's
(fifadllzf.xex.dll, XDK 2.0.20764), from tools/renut_hook_map_street12.txt and out/street12_state_hooks.json (the
222 state setters and getters, by the state tables' index).

- A bound hook at a mapped Katamari address gets FIFA's address and a `street12-nx:` note with the evidence.
- A bound hook with no FIFA counterpart becomes BANJO_RENUT_UNHOOKED_HOOK(_RAW) (compiled, registered nowhere).
- Handlers Katamari left unbound that FIFA has (BIND_BY_HANDLER) are bound at FIFA's address.
- A hook whose FIFA function takes another argument form is bound to a FIFA-form adapter (ADAPTER).
- The widescreen patches (guest/widescreen.cpp, Katamari's own) are left alone: they stay compiled out.
Lines already carrying `street12-nx:` are skipped, so the tool runs once.

  python -I tools/renut_hook_remap_street12.py [--dry-run]
"""
import argparse
import json
import os
import re

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HOOKS = os.path.join(ROOT, 'app', 'src', 'renut_engine', 'gpu', 'd3d', 'hooks')
MAP = os.path.join(ROOT, 'tools', 'renut_hook_map_street12.txt')
STATES = os.path.join(ROOT, 'out', 'street12_state_hooks.json')

# Handlers bound in no Katamari line (Katamari's XDK had no counterpart, or it was too weak a match) that FIFA has.
BIND_BY_HANDLER = {
    'D3DDevice_BlockOnFence_hook': ('827137E0', 'D3DDevice_BlockOnFence: (fence) on VdGlobalDevice\'s device, calls '
                                                'CDevice::BlockOnFence 82713710 with type 6'),
    'D3DResource_GetDevice_hook': ('82705858', 'D3DResource_GetDevice: VdGlobalDevice\'s device into *r4'),
    'D3DArrayTexture_LockRect_hook': ('82702AD0', 'D3DArrayTexture_LockRect: (texture, index, level, locked, rect, '
                                                  'flags) -> Lock2DSurface 82702340'),
}
# FIFA's argument form differs: the hook binds an adapter (the base's ilomilo-nx forms in resource.cpp: XDK 2.0.20209, the nearest to FIFA's).
ADAPTER = {
    'LockResource_hook': 'LockResource_unused_hook',
    'D3D_LockSurface_hook': 'D3D_LockSurface_unused_hook',
    'D3D_Lock2DSurface_hook': 'D3D_Lock2DSurface_unused_hook',
}
LINE = re.compile(r'^(\s*)BANJO_RENUT_(UNHOOKED_)?HOOK(_SHARED)?\((sub_[0-9A-Fa-z]+),\s*([\w:<>]+)\);(.*)$')
RAW = re.compile(r'^(\s*)BANJO_RENUT_(UNHOOKED_)?HOOK_RAW(_SHARED)?\((sub_\w+)\)(.*)$')


def load_map():
    m, evidence = {}, {}
    for line in open(MAP, encoding='utf-8'):
        mm = re.match(r'^([0-9A-F]{8}|-)\s+([0-9A-F]{8}|-)\s+(\S+(?: \(raw\))?)\s+\|\s*(.*)$', line.rstrip())
        if not mm or mm.group(1) == '-':
            continue
        kat, fifa, name, ev = mm.groups()
        if fifa != '-':
            m[kat] = fifa
            evidence[kat] = '%s (%s)' % (name.split()[0], ev[:110])
    for kat, v in json.load(open(STATES, encoding='utf-8')).items():
        m[kat.upper()] = v['new'].upper()
        evidence[kat.upper()] = '%s, state table index (out/street12_state_hooks.json)' % v['what']
    return m, evidence


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--dry-run', action='store_true')
    a = ap.parse_args()
    fifa, evidence = load_map()
    stats = {'moved': 0, 'unhooked': 0, 'bound': 0, 'adapted': 0}
    for name in sorted(os.listdir(HOOKS)):
        if not name.endswith('.cpp'):
            continue
        path = os.path.join(HOOKS, name)
        text = open(path, encoding='utf-8', newline='').read()
        lines = text.split('\n')
        for i, line in enumerate(lines):
            if 'street12-nx:' in line:
                continue
            m = LINE.match(line)
            if m:
                indent, unhooked, shared, sub, handler, rest = m.groups()
                kat = sub[4:].upper()
                target = fifa.get(kat)
                if not unhooked and target:
                    h = ADAPTER.get(handler, handler)
                    note = 'street12-nx: Katamari %s -> FIFA %s, %s' % (sub, 'sub_' + target, evidence[kat])
                    if h != handler:
                        note += '; FIFA\'s argument form: %s' % h
                        stats['adapted'] += 1
                    lines[i] = '%sBANJO_RENUT_HOOK%s(sub_%s, %s);%s  // %s' % (indent, shared or '', target, h, rest, note)
                    stats['moved'] += 1
                elif not unhooked:
                    lines[i] = '%sBANJO_RENUT_UNHOOKED_HOOK%s(%s, %s);%s  // street12-nx: no counterpart found in FIFA\'s ' \
                               'XDK 2.0.20764 (left unregistered)' % (indent, shared or '', sub, handler, rest)
                    stats['unhooked'] += 1
                elif handler in BIND_BY_HANDLER:
                    target, ev = BIND_BY_HANDLER[handler]
                    lines[i] = '%sBANJO_RENUT_HOOK%s(sub_%s, %s);%s  // street12-nx: bound at FIFA sub_%s (Katamari: ' \
                               'unbound), %s' % (indent, shared or '', target, handler, rest, target, ev)
                    stats['bound'] += 1
                continue
            m = RAW.match(line)
            if m:
                indent, unhooked, shared, sub, rest = m.groups()
                kat = sub[4:].upper()
                if sub == 'sub_BeginIndexedVertices' and unhooked:
                    lines[i] = '%sBANJO_RENUT_HOOK_RAW(sub_8271BED0)%s  // street12-nx: FIFA\'s BeginIndexedVertices (Katamari: ' \
                               'absent): (device, primitive, base, vertices, indices, index format, stride, r10, sp+84)' \
                               % (indent, rest)
                    stats['bound'] += 1
                elif not unhooked and kat in fifa:
                    lines[i] = '%sBANJO_RENUT_HOOK_RAW%s(sub_%s)%s  // street12-nx: Katamari %s -> FIFA sub_%s, %s' % (
                        indent, shared or '', fifa[kat], rest, sub, fifa[kat], evidence[kat])
                    stats['moved'] += 1
                elif not unhooked and re.fullmatch(r'sub_[0-9A-F]{8}', sub):
                    lines[i] = '%sBANJO_RENUT_UNHOOKED_HOOK_RAW%s(%s)%s  // street12-nx: no counterpart found in FIFA ' \
                               '(left unregistered)' % (indent, shared or '', sub, rest)
                    stats['unhooked'] += 1
        new = '\n'.join(lines)
        if new != text:
            print('%s: changed' % name)
            if not a.dry_run:
                open(path, 'w', encoding='utf-8', newline='').write(new)
    print(stats)


if __name__ == '__main__':
    main()

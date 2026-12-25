#!/usr/bin/env python3
"""street12-nx (2026-11-28): a call-graph explorer of a generated tree, for binding Renut's hooks to FIFA Street's
Direct3D (XDK 2.0.20764, no reference tree of another game at that XDK on this PC: each hook is found by its code,
its callers and callees, and the kernel imports it calls). Reads the generated code's `// insn` comments.

  python tools/street12_d3d_find.py info GEN sub_X [sub_Y ...]     size, callers, callees, imports, displacements
  python tools/street12_d3d_find.py callers GEN sub_X               every caller with the call's position
  python tools/street12_d3d_find.py dis GEN sub_X                   the function's instructions
  python tools/street12_d3d_find.py grep GEN REGEX [--lo A --hi B]  functions whose instructions match

The index is cached in out/street12_d3d_index.<folder>.pickle (rebuilt when the tree is newer).
"""
import collections
import glob
import os
import pickle
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FUNC = re.compile(r'^DEFINE_REX_FUNC\((sub_[0-9A-F]{8})\)')
INSN = re.compile(r'^\t// (\S.*)$')
CALL = re.compile(r'\b(?:__imp__)?(sub_[0-9A-F]{8})\(ctx, base\)')
IMPORT = re.compile(r'\b__imp__([A-Za-z]\w+)\(ctx, base\)')
DISP = re.compile(r'^(l[bhwd]z?u?x?|lha|lwa|st[bhwd]u?|lfs|lfd|stfs|stfd)\s+[rf]?\w+,(-?\d+)\((r\d+)\)')


def build(gen):
    funcs = {}
    files = sorted(glob.glob(os.path.join(gen, '*_recomp.*.cpp')))
    for path in files:
        cur = None
        for line in open(path, encoding='utf-8', errors='replace'):
            m = FUNC.match(line)
            if m:
                cur = m.group(1)
                funcs[cur] = {'insns': [], 'calls': [], 'imports': [], 'file': os.path.basename(path)}
                continue
            if cur is None:
                continue
            m = INSN.match(line)
            if m:
                funcs[cur]['insns'].append(m.group(1))
                continue
            for c in CALL.findall(line):
                if c != cur or 'bl' in (funcs[cur]['insns'][-1:] or [''])[0]:
                    funcs[cur]['calls'].append((len(funcs[cur]['insns']), c))
            for i in IMPORT.findall(line):
                if not i.startswith('sub_'):
                    funcs[cur]['imports'].append(i)
    callers = collections.defaultdict(list)
    for f, d in funcs.items():
        for pos, c in d['calls']:
            callers[c].append((f, pos))
    return {'funcs': funcs, 'callers': dict(callers)}


def load(gen):
    gen = os.path.normpath(gen)
    cache = os.path.join(ROOT, 'out', 'street12_d3d_index.%s.pickle' % os.path.basename(gen))
    newest = max(os.path.getmtime(p) for p in glob.glob(os.path.join(gen, '*_recomp.*.cpp')))
    if os.path.exists(cache) and os.path.getmtime(cache) > newest:
        return pickle.load(open(cache, 'rb'))
    idx = build(gen)
    pickle.dump(idx, open(cache, 'wb'))
    return idx


def info(idx, name):
    d = idx['funcs'].get(name)
    if not d:
        print(name, 'not a function')
        return
    disp = collections.Counter()
    for t in d['insns']:
        m = DISP.match(t)
        if m and m.group(3) != 'r1':
            disp['%s(%s)' % (m.group(2), m.group(3))] += 1
    calls = []
    for pos, c in d['calls']:
        if c not in calls:
            calls.append(c)
    print('%s  %d insns  %s' % (name, len(d['insns']), d['file']))
    print('  callers (%d): %s' % (len(idx['callers'].get(name, [])),
                                  ' '.join(sorted({f for f, _ in idx['callers'].get(name, [])})[:16])))
    print('  callees: %s' % ' '.join(calls[:24]))
    if d['imports']:
        print('  imports: %s' % ' '.join(dict.fromkeys(d['imports'])))
    print('  displacements: %s' % ' '.join('%s x%d' % (k, v) if v > 1 else k for k, v in disp.most_common(40)))


def main():
    cmd, gen = sys.argv[1], sys.argv[2]
    idx = load(gen)
    if cmd == 'run':  # several queries in one process: "dis sub_X" "info sub_Y" ...
        for q in sys.argv[3:]:
            print('==', q)
            run(idx, q.split()[0], q.split()[1:])
        return
    run(idx, cmd, sys.argv[3:])


def run(idx, cmd, args):
    if cmd == 'disl':  # one line per function
        base = int(args[0][4:], 16)
        print('; '.join(idx['funcs'][args[0]]['insns']))
    elif cmd == 'args':  # argument registers read before written, in program order up to the first call (an indicator)
        for name in args:
            seen, written = [], set()
            for t in idx['funcs'][name]['insns']:
                op = t.split()[0] if t.split() else ''
                if op == 'bl' and 0x82737DF0 <= int(t.split()[1], 16) < 0x82737EA0:
                    continue  # __savegprlr / __savefpr helpers of the prologue (they read no argument register)
                if op in ('bl', 'bctrl', 'blr') or op.startswith('b ') or op == 'b':
                    break
                parts = t.split(None, 1)
                if len(parts) < 2:
                    continue
                ops = [o.strip() for o in parts[1].split(',')]
                reg = re.compile(r'\b([rf]\d+)\b')
                if op.startswith(('st', 'cmp', 'mt', 'tw', 'dcb')):
                    dest, srcs = None, reg.findall(parts[1])
                else:
                    first = reg.findall(ops[0])
                    dest = first[0] if first else None
                    srcs = reg.findall(','.join(ops[1:]))
                    if op.endswith('u') and op.startswith('l'):  # load with update also writes its base
                        pass
                for r in srcs:
                    if (r.startswith('r') and 3 <= int(r[1:]) <= 10 or r.startswith('f') and 1 <= int(r[1:]) <= 8) \
                            and r not in written and r not in seen:
                        seen.append(r)
                if dest:
                    written.add(dest)
            print('%s args: %s' % (name, ' '.join(sorted(seen, key=lambda r: (r[0], int(r[1:]))))))
    elif cmd == 'info':
        for n in args:
            info(idx, n)
    elif cmd == 'callers':
        for f, pos in sorted(idx['callers'].get(args[0], [])):
            print(f, '@%d' % pos, len(idx['funcs'][f]['insns']))
    elif cmd == 'dis':
        base = int(args[0][4:], 16)
        for i, t in enumerate(idx['funcs'][args[0]]['insns']):
            print('%08X  %s' % (base + 4 * i, t))
    elif cmd == 'grep':
        rx = re.compile(args[0])
        lo = int(args[args.index('--lo') + 1], 16) if '--lo' in args else 0
        hi = int(args[args.index('--hi') + 1], 16) if '--hi' in args else 0xFFFFFFFF
        for f, d in sorted(idx['funcs'].items()):
            if lo <= int(f[4:], 16) < hi:
                hits = [t for t in d['insns'] if rx.search(t)]
                if hits:
                    print(f, len(d['insns']), '|', '; '.join(hits[:4]))


if __name__ == '__main__':
    main()

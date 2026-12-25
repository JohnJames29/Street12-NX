#!/usr/bin/env python3
"""street12-nx (2026-11-29): the 10 s performance windows of a console run's log, for the release (Street12-NX, its
Spanish deko3d lines) and the rebased build (Renut's lines), as one table: time, fps, GPU ms a frame, draws a frame and,
for the rebased build, the render thread's busy ms and the frame pacing (1 % / 0.1 % lows, 99th percentile, longest).
Windows are tagged by draws a frame (menus and loading screens draw few; the 3D scenes many) so scenes can be compared.

  python tools/console_perf_series.py <log> [--csv out.csv] [--min-draws 400]
"""
import argparse
import re
import statistics

TS = r'^\[(\d{4}-\d\d-\d\d \d\d:\d\d:\d\d\.\d+)\]'
# release: [deko3d] ultimos 10 s: 59.0 fotogramas/s, 160 dibujos por fotograma ...; GPU 11.10 ms por fotograma
REL = re.compile(TS + r'.*\[deko3d\] ultimos ([\d.]+) s: ([\d.]+) fotogramas/s, (\d+) dibujos por fotograma.*?GPU ([\d.]+) ms por fotograma')
REL_SWAP = re.compile(TS + r'.*\[gpu\] ([\d.]+) s: (\d+) swaps \(([\d.]+)/s\), (\d+) draws.*?(\d+) vblanks')
# rebased: [renut] 10 s: 600 game frames (60.0 fps), render thread busy 5.1 ms a frame (600 frames), GPU 9.8 ms a frame (600 frames); 123456 draws
RB = re.compile(TS + r'.*\[renut\] ([\d.]+) s: (\d+) game frames \(([\d.]+) fps\), render thread busy ([\d.]+) ms a frame \(\d+ frames\), GPU ([\d.]+) ms a frame \(\d+ frames\); (\d+) draws')
RB_PACE = re.compile(TS + r'.*\[renut\] frame pacing.*?mean ([\d.]+) ms \(([\d.]+) fps\); 1 % low ([\d.]+) fps.*?0\.1 % low ([\d.]+) fps.*?percentiles ([\d.]+) / ([\d.]+) / ([\d.]+) / ([\d.]+) ms, the longest ([\d.]+) ms')


def parse(path):
    rows, paces = [], {}
    for line in open(path, encoding='utf-8', errors='replace'):
        m = REL.match(line)
        if m:
            t, win, fps, dpf, gpu = m.groups()
            rows.append(dict(t=t[11:19], build='release', fps=float(fps), gpu=float(gpu), dpf=int(dpf), win=float(win)))
            continue
        m = RB.match(line)
        if m:
            t, win, frames, fps, rt, gpu, draws = m.groups()
            fr = max(int(frames), 1)
            rows.append(dict(t=t[11:19], build='rebased', fps=float(fps), gpu=float(gpu), rt=float(rt),
                             dpf=int(int(draws) / fr), win=float(win)))
            continue
        m = RB_PACE.match(line)
        if m:
            g = m.groups()
            paces[g[0][11:19]] = dict(low1=float(g[3]), low01=float(g[4]), p99=float(g[8]), longest=float(g[9]))
    # attach each pacing line to the window logged within a second of it
    for r in rows:
        for k, p in paces.items():
            if abs(_sec(k) - _sec(r['t'])) <= 1:
                r.update(p)
    return rows


def _sec(hms):
    h, m, s = hms.split(':')
    return int(h) * 3600 + int(m) * 60 + float(s)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('log')
    ap.add_argument('--csv')
    ap.add_argument('--min-draws', type=int, default=400, help='draws a frame from which a window counts as a 3D scene')
    a = ap.parse_args()
    rows = parse(a.log)
    cols = ['t', 'build', 'win', 'fps', 'gpu', 'rt', 'dpf', 'low1', 'low01', 'p99', 'longest']
    print(' '.join('%8s' % c for c in cols))
    for r in rows:
        print(' '.join('%8s' % (('%.2f' % r[c]) if isinstance(r.get(c), float) else r.get(c, '-')) for c in cols))
    if a.csv:
        with open(a.csv, 'w', encoding='utf-8') as f:
            f.write(','.join(cols) + '\n')
            for r in rows:
                f.write(','.join(str(r.get(c, '')) for c in cols) + '\n')
    scene = [r for r in rows if r['dpf'] >= a.min_draws and r['win'] <= 11]
    if scene:
        fps = [r['fps'] for r in scene]
        gpu = [r['gpu'] for r in scene]
        print('\n3D-scene windows (>= %d draws a frame): %d; fps mean %.2f min %.2f; GPU ms mean %.2f max %.2f'
              % (a.min_draws, len(scene), statistics.mean(fps), min(fps), statistics.mean(gpu), max(gpu)))
        rt = [r['rt'] for r in scene if 'rt' in r]
        if rt:
            print('render thread busy ms mean %.2f max %.2f' % (statistics.mean(rt), max(rt)))
        lows = [r['low1'] for r in scene if 'low1' in r]
        if lows:
            print('1 %% low fps mean %.2f worst %.2f; longest frame %.1f ms'
                  % (statistics.mean(lows), min(lows), max(r.get('longest', 0) for r in scene)))


if __name__ == '__main__':
    main()

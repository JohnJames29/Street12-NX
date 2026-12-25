#!/usr/bin/env python3
"""street12-nx (2026-12-05, the shader cache for the release): vertex shader specialisations moved onto every vertex shader.

The base's predictor (tools/deko3d_variant_predict.py, port 509) on FIFA Street's own lists reached at most 98.3 % of
the known game from a 350-record sample (120 neighbours, 48 states): of the 7 truth variants it never made, 6 were
vertex shader variants (an unseen vertex shader with a pixel input mask, 905, and the vertex fetch words 1000-1004
the sample's records use). A vertex variant's key is the shader and its declared constants, so each specialisation the
sample's pipelines give a vertex shader is made for every vertex shader too (the pixel stage of each line is a sample
pipeline's own: nothing new for it). One line per new vertex variant, in deko3d_variant_predict.py's format, scored
below the predictor's lowest so --predicted-min-score still cuts them first.

  python tools/street12_vs_transplant.py --sample LIST [--sample LIST] --out FILE [--score 0.0001]
"""
import argparse
import glob
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import deko3d_variant_cache as dvc  # noqa: E402

ROOT = os.path.dirname(HERE)
GLSL = os.path.join(ROOT, 'out', 'deko3d_shaders', 'glsl_opt')


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--sample', action='append', required=True)
    ap.add_argument('--glsl', default=GLSL)
    ap.add_argument('--out', required=True)
    ap.add_argument('--score', type=float, default=0.0001)
    a = ap.parse_args()
    sample = [p for path in a.sample for p in dvc.read_list(path, False, (), primary_only=True)]
    cache = {}

    def shader(prefix, h):
        if (prefix, h) not in cache:
            p = os.path.join(a.glsl, f'{prefix}_{h}.glsl')
            t = open(p, 'rb').read().decode('utf-8') if os.path.isfile(p) else None
            cache[(prefix, h)] = (t, dvc.spec_defaults(t)) if t is not None else None
        return cache[(prefix, h)]

    vs_all = sorted(os.path.basename(p)[3:-5] for p in glob.glob(os.path.join(a.glsl, 'vs_*.glsl')))
    seen, lines = set(), []
    for (vs0, ps), spec in sample:
        no_ps = ps == '0' * 16
        psh = None if no_ps else shader('ps', ps)
        for vs in vs_all:
            vsh = shader('vs', vs)
            if vsh is None:
                continue
            ss = dvc.stage_spec('vs', spec, vsh[0], psh[0] if psh else None, not no_ps)
            key = (vs, tuple((cid, ss[cid]) for cid, d in vsh[1] if cid in ss and ss[cid] != d))
            if key in seen:
                continue
            seen.add(key)
            if vs == vs0:
                continue  # the sample's own
            words = ' '.join(f'{k}={v}' for k, v in sorted(spec.items()))
            lines.append(f'vs {vs} ps {ps} score={a.score:.6f} {words}\n')
    with open(a.out, 'w', encoding='utf-8') as f:
        f.writelines(lines)
    print(f'street12_vs_transplant: {len(sample)} sample pipelines, {len(vs_all)} vertex shaders: {len(lines)} new '
          f'vertex variants -> {a.out}')


if __name__ == '__main__':
    main()

#!/usr/bin/env python3
"""street12-nx (2026-12-24, OLED edcc87fd): EA's limiter (fifadllzf sub_8327DD30, the mixer's hottest function, 10.6 % of a core
in the big arenas) picks an exponent per sample, "envelope > threshold ? [r30+72] : f14", with a branch: 64 of them unrolled, on
sound, so badly predicted. 29 % of the function's samples lay on the instruction after one. Here each is a load and a select.

In the localized copy's running form only (f_sub_8327DD30; the guard's o_ form keeps the original's statements). Exact: [r30+72]
is read either way (its neighbour [r30+68] was just read, and nothing between can write it), and the register the taken side also
loads is overwritten before it is read (checked at every site, which is left alone otherwise).

  python tools/street12_limiter_select.py --hot app/generated/fifadllzf/hot      (tools/post_codegen.py; again: changes nothing)
"""
import argparse
import os
import re

HELPER = '''#ifndef STREET12_SELECT
#define STREET12_SELECT
#if defined(__aarch64__)
[[gnu::always_inline]] static inline u32 Street12Select(bool c, u32 a, u32 b) {
  u32 r;
  __asm__("cmp %w1, #0\\n\\tcsel %w0, %w2, %w3, ne" : "=r"(r) : "r"(c), "r"(a), "r"(b) : "cc");
  return r;
}
[[gnu::always_inline]] static inline double Street12Select(bool c, double a, double b) {
  double r;
  __asm__("cmp %w1, #0\\n\\tfcsel %d0, %d2, %d3, ne" : "=w"(r) : "r"(c), "w"(a), "w"(b) : "cc");
  return r;
}
#else
template <class T> static inline T Street12Select(bool c, T a, T b) { return c ? a : b; }
#endif
#endif
'''
HIT = r'(?:\ts\.Hit\(\d+\);\n)?'
OFF = r'(?:\tREX_FLUSH_KNOWN_OFF\(\);\n)?'
STOP = r'(?:\tif \(s\.Stopped\(\)\) return;\n)'
STORED = re.compile(
    r'\tif \(!cr6\.gt\) goto (loc_\w+);\n' + HIT + OFF +
    r'\t(fb\d+)\.u32 = (REX_LOAD_D_U32\(r30\.u32, 72\));\n'
    r'\t((?:l+_)?f\d+)\.f64 = rex::ppc::SingleToDoublePure\(\2\.u32\);\n'
    r'\ttemp\.u32 = rex::ppc::QuietSingleBits\(\2\.u32\);\n'
    r'\t(BANJO_HOT_STORE_D_U32\w*)\(((?:l+_)?r1\.u32, \d+), temp\.u32\);\n' + STOP +
    r'\tgoto (loc_\w+);\n\1:\n' + HIT + OFF +
    r'\tBANJO_HOT_STORE_D_F32BE\w*\(\6, f14\.f64\);\n' + STOP + r'(?=\7:\n)')
PICKED = re.compile(
    r'\tif \(!cr6\.gt\) goto (loc_\w+);\n' + HIT + OFF +
    r'\t((?:l+_)?f\d+)\.f64 = (double\(REX_LOAD_D_F32\(r30\.u32, 72\)\));\n'
    r'\tgoto (loc_\w+);\n\1:\n' + HIT + OFF +
    r'\t\2\.f64 = f14\.f64;\n(?=\4:\n)')


def overwritten(rest, reg):
    """The first statement after the join that names reg assigns it and does not read it."""
    for line in rest.split('\n', 400)[:400]:
        m = re.search(r'\b' + re.escape(reg) + r'\b', line)
        if m:
            a = re.match(r'\t' + re.escape(reg) + r'\.f64 = (.*)$', line)
            return bool(a) and not re.search(r'\b' + re.escape(reg) + r'\b', a.group(1))
        if re.search(r'\b(goto|return|f_sub_\w+)\b', line) and 'Stopped' not in line:
            return False
    return False


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--hot', required=True)
    path = os.path.join(ap.parse_args().hot, 'n_8327DD30.h')
    if not os.path.isfile(path):
        print('street12_limiter_select: no copy of sub_8327DD30, nothing done')
        return
    text = open(path, encoding='utf-8', newline='').read()
    crlf = '\r\n' in text
    text = text.replace('\r\n', '\n')
    if 'Street12Select(' in text:
        print('street12_limiter_select: done already')
        return
    start = re.search(r'^.*static void f_sub_8327DD30\(.*\{\n', text, re.M)
    end = text.index('\n}\n', start.end())
    body, kept = text[start.end():end], [0]

    def stored(m):
        if not overwritten(body[m.end():], m.group(4)):
            kept[0] += 1
            return m.group(0)
        return (f'\t{m.group(2)}.u32 = {m.group(3)};\n'
                f'\ttemp.u32 = Street12Select(cr6.gt, rex::ppc::QuietSingleBits({m.group(2)}.u32), '
                f'std::bit_cast<u32>(float(f14.f64)));\n'
                f'\t{m.group(5)}({m.group(6)}, temp.u32);\n\tif (s.Stopped()) return;\n')

    new, a = STORED.subn(stored, body)
    new, b = PICKED.subn(lambda m: f'\t{m.group(2)}.f64 = Street12Select(cr6.gt, {m.group(3)}, f14.f64);\n', new)
    # labels nobody jumps to any more
    for label in set(re.findall(r'^(loc_\w+):$', new, re.M)):
        if not re.search(r'goto ' + label + r';', new):
            new = new.replace(label + ':\n', '')
    text = text[:start.end()] + new + text[end:]
    at = text.index('namespace ')
    text = text[:at] + HELPER + text[at:]
    open(path, 'w', encoding='utf-8', newline='').write(text.replace('\n', '\r\n') if crlf else text)
    print(f'street12_limiter_select: {a - kept[0]} stored and {b} kept picks are selects ({kept[0]} sites left as they were)')


if __name__ == '__main__':
    main()

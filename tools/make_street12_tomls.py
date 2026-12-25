#!/usr/bin/env python3
"""street12-nx (2026-11-28): the console package's tomls (docs/rebasing-a-port-prompt.md, step 10), from the player's
toml app/street12_switch.toml. The NRO's settings are compiled in (app/street12_switch_defaults.toml: logs off, no
profiler, no diagnostics) and it reads one file over them, sdmc:/switch/street12-nx/street12-nx.toml; each of these does
something only under that name (copy it over street12-nx.toml).

  street12-nx.toml       the shipped settings with the test session's logs on (log_level info on its own writer
                         thread, the SDK's stack sampler into logs/rex/rex_profile.log): what a test sends back.
  street12-nx_play.toml  the shipped settings exactly (the player's options; warnings and errors logged, no profiler).
  street12-nx_ab.toml    street12-nx_isolated.toml with an in-run A/B list of the base's renderer targets, 30 s halves, and
                         target 1 as the control (Vulkan's precise barriers: does nothing on deko3d). Katamari's
                         list without its own target 69, and without 70 (no localized copies in this build yet).
  street12-nx_isolated.toml  street12-nx.toml for a test install in a folder of its own
                         (sdmc:/switch/street12-nx-ultimate/): it reads the game files of the player's install,
                         sdmc:/switch/street12-nx/GameData, and keeps its own profiles, cache and logs beside its NRO,
                         so the player's install and saves are untouched (the game only reads its files).

  python tools/make_street12_tomls.py [--out dist/switch/street12-nx]

A key appended at the end of a toml lands in its last table ([input_p2]): every key here goes above the first table.
"""
import argparse
import os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

LOGS = [
    ('# The test session\'s logs (street12-nx_play.toml has warnings and errors only): logs/rex/ next to the NRO. Please', None),
    ('# send that folder back after a test.', None),
    ('log_level', '"info"'),
    ('log_file_writer', 'true'),
    ('switch_profile_stacks', 'true'),
]

AB = [
    ('# In-run A/B (the base\'s banjo_renut_ab_targets): each target is switched on and off for 30 s each, in turn, and', None),
    ('# the 10 s report has a "[renut A/B]" line per target with its halves so far. 25 the lean executor, 28 render-state', None),
    ('# numbers by content, 22 whole-buffer copies, 26 setters marking only changed values, 33 merged draws, 42 mesh', None),
    ('# objects; 1 the control (does nothing on deko3d: its halves show the noise). Compare a scene by frame, not by time.', None),
    ('banjo_renut_ab_targets', '"25,28,22,26,33,42,1"'),
    ('banjo_renut_ab_s', '30'),
]


ISOLATED = [
    ("# A test install beside the player's: the game files of sdmc:/switch/street12-nx/ (read only); profiles, cache and", None),
    ("# logs stay in this NRO's own folder.", None),
    ('game_data_root', '"/switch/street12-nx/GameData"')  # the original's test packages' form (an sdmc: path is taken as relative: sdk/src/core/filesystem_posix.cpp),
]


def insert_top(text, entries, what):
    lines = text.split('\n')
    at = next((i for i, l in enumerate(lines) if l.strip().startswith('[')), len(lines))
    block = [''] if at and lines[at - 1].strip() else []
    for k, v in entries:
        block.append(k if v is None else '%s = %s' % (k, v))
    block.append('')
    head = '# %s (made by tools/make_street12_tomls.py from app/street12_switch.toml)' % what
    return '\n'.join([head] + lines[:at] + block + lines[at:])


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--out', default=os.path.join(ROOT, 'dist', 'switch', 'street12-nx'))
    a = ap.parse_args()
    src = open(os.path.join(ROOT, 'app', 'street12_switch.toml'), encoding='utf-8').read().replace('\r\n', '\n')
    logs = src.index('# Log: "warn"')  # a key may be in a toml once: the test tomls have LOGS in the player's block's place
    plain = src[:logs] + src[src.index('\n\n', logs) + 2:]
    os.makedirs(a.out, exist_ok=True)
    outs = {
        'street12-nx.toml': insert_top(plain, LOGS, 'street12-nx.toml: the shipped settings, the test session\'s logs on'),
        'street12-nx_play.toml': '# street12-nx_play.toml: the shipped settings (made by '
                                 'tools/make_street12_tomls.py)\n' + src,
        # With the test folder's game_data_root: in the release layout it names that folder's own GameData anyway.
        'street12-nx_ab.toml': insert_top(plain, ISOLATED + LOGS + AB,
                                          'street12-nx_ab.toml: the test toml with the in-run A/B list'),
        'street12-nx_isolated.toml': insert_top(plain, ISOLATED + LOGS,
                                                'street12-nx_isolated.toml: the test toml for an install of its own'),
    }
    for name, text in outs.items():
        with open(os.path.join(a.out, name), 'w', encoding='utf-8', newline='\n') as f:
            f.write(text if text.endswith('\n') else text + '\n')
        print('wrote', os.path.join(a.out, name))


if __name__ == '__main__':
    main()

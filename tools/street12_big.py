#!/usr/bin/env python3
"""street12-nx (2026-11-30, the Switch polish): FIFA Street's BIG4 archives (data*.big): list or extract their files.

  python tools/street12_big.py list <data.big> [pattern]
  python tools/street12_big.py extract <data.big> <name> <out>

BIG4: 'BIG4', u32 LE archive size, u32 BE file count, u32 BE header size, then per file u32 BE offset, u32 BE size and
a NUL-terminated name.
"""
import fnmatch
import struct
import sys


def entries(path):
    with open(path, 'rb') as f:
        head = f.read(16)
        if head[:4] != b'BIG4':
            raise SystemExit('%s: not a BIG4 archive' % path)
        count, hsize = struct.unpack('>II', head[8:16])
        table = f.read(hsize - 16)
    out, p = [], 0
    for _ in range(count):
        off, size = struct.unpack('>II', table[p:p + 8])
        end = table.index(b'\0', p + 8)
        out.append((table[p + 8:end].decode('latin-1'), off, size))
        p = end + 1
    return out


def main():
    cmd, path = sys.argv[1], sys.argv[2]
    if cmd == 'list':
        pat = sys.argv[3] if len(sys.argv) > 3 else '*'
        for name, off, size in entries(path):
            if fnmatch.fnmatch(name.lower(), pat.lower()):
                print('%10d %10d %s' % (off, size, name))
    elif cmd == 'extract':
        want = sys.argv[3]
        for name, off, size in entries(path):
            if name == want:
                with open(path, 'rb') as f:
                    f.seek(off)
                    open(sys.argv[4], 'wb').write(f.read(size))
                return
        raise SystemExit('not found: ' + want)


if __name__ == '__main__':
    main()

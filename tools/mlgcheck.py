#!/usr/bin/env python3
"""tools/mlgcheck.py <plik.mlg | katalog>... - sprawdza pliki logu: nagłówek, sumy kontrolne, numerację i odstępy."""
import glob
import os
import struct
import sys


def check(path):
    b = open(path, 'rb').read()
    if b[:6] != b'MLVLG\0':
        print(f'{path}: zły nagłówek')
        return False
    _, _, _, data, values, nf = struct.unpack('>HIHIHH', b[6:22])
    names = [b[22 + 55 * i + 1:22 + 55 * i + 35].split(b'\0')[0].decode() for i in range(nf)]
    body, size = b[data:], values + 5
    bad = skipped = 0
    prev = count = None
    steps, rows = [], []
    for k in range(len(body) // size):
        r = body[k * size:(k + 1) * size]
        if r[0] != 0 or sum(r[4:-1]) & 255 != r[-1]:
            bad += 1
            continue
        t = struct.unpack('>H', r[2:4])[0]
        if prev is not None:
            steps.append(((t - prev) & 0xFFFF) / 100)
            skipped += (count + 1) & 255 != r[1]
        prev, count = t, r[1]
        rows.append(struct.unpack(f'>{nf}f', r[4:-1]))
    print(f'{path}: pól {nf}, rekordów {len(rows)}, złe sumy {bad}, przerwana numeracja {skipped}, '
          f'{sum(steps) / 1000:.1f} s, odstęp śr. {sum(steps) / max(1, len(steps)):.1f} ms, maks. {max(steps, default=0):.0f} ms')
    for name, col in zip(names, zip(*rows)):
        print(f'  {name:14} {min(col):8.4g} .. {max(col):.4g}')
    return bad == 0 and skipped == 0 and len(rows) > 0


files = []
for a in sys.argv[1:]:
    files += sorted(glob.glob(a + '/*.[mM][lL][gG]')) if os.path.isdir(a) else [a]
if not files:
    sys.exit(__doc__)
sys.exit(0 if all([check(f) for f in files]) else 1)

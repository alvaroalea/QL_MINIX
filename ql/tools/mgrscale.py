#!/usr/bin/env python3
"""mgrscale.py SRCDIR DSTDIR W H: scale the MGR bitmaps ("yz" files, 1 bit) of a directory to WxH.
Used for the pictures of mgrbd: a level has 35x26 squares, which at the original size (18x12) do not fit in 512x256."""
import os, sys

def load(p):
    b = open(p, 'rb').read()
    assert b[:2] in (b'yz', b'zz'), p
    w, h = ((b[2] - 32) << 6) + b[3] - 32, ((b[4] - 32) << 6) + b[5] - 32
    off, row = (8, (w + 7) // 8) if b[:2] == b'yz' else (6, (w + 15) // 16 * 2)
    return w, h, [[b[off + y * row + x // 8] >> (7 - x % 8) & 1 for x in range(w)] for y in range(h)]

def area(a, b, n, m):       # part of the source pixel b (of m) under the target pixel a (of n)
    return max(0.0, min((a + 1) * m / n, b + 1) - max(a * m / n, b))

src, dst, W, H = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4])
os.makedirs(dst, exist_ok=True)
for f in sorted(os.listdir(src)):
    w, h, px = load(os.path.join(src, f))
    out = bytearray(b'yz' + bytes([32 + (W >> 6), 32 + (W & 63), 32 + (H >> 6), 32 + (H & 63), 33, 32]))
    for y in range(H):
        row = 0
        for x in range(W):
            s = sum(area(y, j, H, h) * area(x, i, W, w) * px[j][i] for j in range(h) for i in range(w))
            row = row << 1 | (s * 2 >= (w / W) * (h / H))
        out += (row << (-W % 8)).to_bytes((W + 7) // 8, 'big')
    open(os.path.join(dst, f), 'wb').write(out)

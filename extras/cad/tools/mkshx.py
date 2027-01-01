#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 Alvaro Alea
"""
mkshx.py IN.jhf OUT.SHX NAME - Hershey letters as a compiled shape file

The output is the format of the fonts of AutoCAD up to Release 12 ("AutoCAD-86
shapes V1.0"): a table of (character, bytes) and the definitions, NAME 0 bytes. In
them 1 = pen down, 2 = up, 8 dx dy = one move, 9 dx dy ... 0 0 = several, 0 = end.
Shape 0 is the font itself: height of the capitals and depth under the base line.
IN.jhf has the characters 32-127 in order, one per line (a line may go on in the next).
"""
import struct
import sys

ABOVE, BELOW = 21, 7


def glyphs(path):
    data = open(path).read().replace('\r', '').split('\n')
    i, out = 0, []
    while i < len(data):
        l = data[i]
        i += 1
        if len(l) < 8:
            continue
        n = int(l[5:8])
        while len(l) < 8 + 2 * n and i < len(data):
            l += data[i]
            i += 1
        p = [(ord(l[k]) - 82, ord(l[k + 1]) - 82) if l[k:k + 2] != ' R' else None
             for k in range(8, 8 + 2 * n, 2)]
        out.append((p[0][0], p[0][1], p[1:]))
    return out


def shape(left, right, pts):
    """the base line is y = 9 of Hershey (y down), the origin is the left edge"""
    out, x, y, strokes, cur = [], 0, 0, [], []
    for p in pts + [None]:
        if p is None:
            if cur:
                strokes.append(cur)
            cur = []
        else:
            cur.append((p[0] - left, 9 - p[1]))

    def b(v):
        if not -127 <= v <= 127:
            raise SystemExit('a move is too long')
        return v & 255
    for s in strokes:
        out += [2, 8, b(s[0][0] - x), b(s[0][1] - y), 1]
        x, y = s[0]
        mv = []
        for q in s[1:]:
            if q != (x, y):
                mv += [b(q[0] - x), b(q[1] - y)]
                x, y = q
        if len(mv) == 2:
            out += [8] + mv
        elif mv:
            out += [9] + mv + [0, 0]
    out += [2, 8, b(right - left - x), b(-y), 0]
    return out


def main():
    if len(sys.argv) != 4:
        raise SystemExit(__doc__)
    g = glyphs(sys.argv[1])
    if len(g) < 95:
        raise SystemExit('%d characters only' % len(g))
    defs = [(0, sys.argv[3].encode() + bytes([0, ABOVE, BELOW, 2, 0]))]
    defs.append((10, bytes([0, 2, 8, 0, (-36) & 255, 0])))
    for k in range(95):
        defs.append((32 + k, bytes([0] + shape(*g[k]))))
    # %%d %%p %%c: degree, plus or minus, diameter
    circ = [(3, 0), (2, 2), (0, 3), (-2, 2), (-3, 0), (-2, -2), (0, -3), (2, -2), (3, 0)]
    defs.append((127, bytes([0] + shape(-7, 7, [(x, y - 8) for x, y in circ]))))
    defs.append((128, bytes([0] + shape(-13, 13, [(0, -9), (0, 7), None, (-8, -1), (8, -1), None,
                                                  (-8, 9), (8, 9)]))))
    big = [(8, 0), (6, 6), (0, 8), (-6, 6), (-8, 0), (-6, -6), (0, -8), (6, -6), (8, 0)]
    defs.append((129, bytes([0] + shape(-11, 11, big + [None, (-8, 10), (8, -10)]))))
    out = b'AutoCAD-86 shapes V1.0\r\n\x1a' + struct.pack('<HHH', 0, 129, len(defs))
    for c, d in defs:
        out += struct.pack('<HH', c, len(d))
    out += b''.join(d for c, d in defs)
    with open(sys.argv[2], 'wb') as f:
        f.write(out)
    print('%s: %d characters, %d bytes' % (sys.argv[2], len(defs) - 2, len(out)))


if __name__ == '__main__':
    main()

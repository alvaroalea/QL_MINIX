#!/usr/bin/env python3
"""Decode the Minix/QL text console (64x32 cells of 8x8, font8) from screen memory."""
import re, sys

def load_font():
    s = open('/home/alvaro/src/QL_MINIX/src/kernel/stfnt.c').read()
    i = s.index('font8[]')
    body = s[i:s.index('};', i)]
    vals = [int(x, 16) for x in re.findall(r'0x([0-9A-Fa-f]{2})', body)]
    return {c: tuple(vals[c * 8:c * 8 + 8]) for c in range(128)}

FONT = load_font()
REV = {}
for c, g in FONT.items():
    if 32 <= c < 127:
        REV[g] = chr(c)

def decode(mem):
    """mem: 32768 bytes of screen memory.  Returns list of 32 strings."""
    rows = []
    for r in range(32):
        line = ''
        for col in range(64):
            glyph = []
            for y in range(8):
                o = (r * 8 + y) * 128 + col * 2
                g, rd = mem[o], mem[o + 1]
                glyph.append(g | rd)
            ch = REV.get(tuple(glyph))
            if ch is None:
                ch = ' ' if not any(glyph) else '?'
            line += ch
        rows.append(line.rstrip())
    return rows

if __name__ == '__main__':
    import time
    sys.path.insert(0, '/home/alvaro/src/QL_MINIX/ql/tools')
    from qtest import Q
    q = Q('/home/alvaro/src/QL_MINIX/ql', sys.argv[1])
    time.sleep(float(sys.argv[2]))
    for l in decode(q.mem(0x20000, 0x8000)):
        if l: print(l)
    q.close()

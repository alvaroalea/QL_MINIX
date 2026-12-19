#!/usr/bin/env python3
"""shotpng.py OUT.png : helper for runcmds-style scripts: render a QL mode-4 screen dump (32 KB) to PNG (2x scaled).
usage from python: shotpng.render(mem_bytes, path)"""
import struct, zlib
def render(mem, path, scale=2):
    W, H = 512, 256
    pal = {(0, 0): (0, 0, 0), (1, 0): (0, 200, 0), (0, 1): (200, 0, 0), (1, 1): (255, 255, 255)}
    rows = []
    for y in range(H):
        line = bytearray()
        for g in range(64):
            gb, rb = mem[y * 128 + g * 2], mem[y * 128 + g * 2 + 1]
            for b in range(7, -1, -1):
                line += bytes(pal[((gb >> b) & 1, (rb >> b) & 1)]) * scale
        for _ in range(scale): rows.append(b'\0' + bytes(line))
    raw = b''.join(rows)
    def chunk(t, d): return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
    png = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', W * scale, H * scale, 8, 2, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(raw)) + chunk(b'IEND', b'')
    open(path, 'wb').write(png)

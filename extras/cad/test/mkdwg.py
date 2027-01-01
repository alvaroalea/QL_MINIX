#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 Alvaro Alea
"""
mkdwg.py OUT.DWG - a drawing with the 2D entities, in the format that src/dwg.c expects of
Release 10. It tests the reader against our idea of the format, not against AutoCAD.
The entity 5 has a wrong size on purpose: it has to be counted and skipped.
"""
import math
import struct
import sys


def d(*v):
    return struct.pack('<%dd' % len(v), *v)


def w(*v):
    return struct.pack('<%dH' % len(v), *v)


def ent(t, data, layer=0, opt=0, flags=0, head=b''):
    return struct.pack('<BBHHH', t, flags, 8 + len(head) + len(data), layer, opt) + head + data


def txt(s):
    return w(len(s)) + s.encode()


def rec(size, flag, name, rest):
    return (bytes([flag]) + name.encode().ljust(32, b'\0') + rest).ljust(size, b'\0')


ents = b''.join([
    ent(1, d(0, 0, 10, 0)),
    ent(1, d(10, 0, 10, 8), 1, 0, 3, b'\x03\x01'),                     # colour 3, line type 1
    ent(2, d(1, 1)),
    ent(3, d(5, 4, 2)),
    ent(1, d(0, 0, 10)),                                               # bad size
    ent(8, d(5, 4, 3, 0, math.pi / 2)),
    ent(7, d(1, 6, 0.5) + txt('R10') + d(math.radians(30)), 1, 1),
    ent(7, d(6, 6, 0.5) + txt('CENTRE') + b'\x01' + d(7, 6), 1, 32 | 64),
    ent(9, d(0, 1, 0, 1.2, 2, 1, 2, 1.2)),
    ent(11, d(3, 1, 4, 1, 3, 2, 4, 2)),
    ent(129, d(0, 0, 99, 99)),                                         # erased
    ent(19, b'\x01' + d(0.1, 0.1), 0, 7),
    ent(20, d(1, 3)), ent(20, d(2, 3, 0.5), 0, 4), ent(20, d(2, 4)),
    ent(17, struct.pack('<I', 0)),
    ent(14, w(0) + d(8, 2, 2, 2, math.pi / 2), 0, 7),
    ent(14, w(0) + d(0, 9) + w(3, 2) + d(1.5, 1.5), 0, 16 | 32 | 64 | 128),
    ent(23, w(1) + d(10, -2, 0, 5, -2) + txt('<> mm') + d(0, 0, 0, 10, 0, 0), 1, 4 | 8 | 16),
    ent(23, w(0) + d(10, 9, 0, 5, 9, 1)),                              # not as it should be: only its block
])
blk = ent(12, d(1, 1)) + ent(1, d(1, 1, 2, 1)) + ent(3, d(1.5, 1, 0.25)) + ent(13, b'')
dim = len(blk)
blk += ent(12, d(0, 0)) + ent(1, d(0, -2, 10, -2)) + ent(7, d(4, -1.8, 0.4) + txt('10 mm')) + ent(13, b'')
tabs = [(37, [rec(37, 0x40, 'BOLT', struct.pack('<I', 0x40000000)), rec(37, 0x41, '*D0', struct.pack('<I', 0x40000000 | dim))]),
        (37, [rec(37, 0x40, '0', w(7, 0)), rec(37, 0x40, 'NOTES', w(1, 1))]),
        (194, [rec(194, 0, 'STANDARD', d(0, 1, 0) + b'\0' + d(0.2) + b'txt')]),
        (187, [rec(187, 0x40, 'CONTINUOUS', b''), rec(187, 0x40, 'CENTER', b'')]),
        (149, [])]
start = 0x200
pos = start + len(ents)
head = b''
body = b''
for size, recs in tabs:
    head += struct.pack('<HHHI', size, len(recs), 0, pos)
    body += b''.join(recs)
    pos += size * len(recs)
vport = b'\0*ACTIVE'.ljust(65, b'\0') + d(0, 0, 0, 0, 0, 1)
data = b'AC1006' + bytes(0x14 - 6) + struct.pack('<4I', start, start + len(ents), pos, 0x40000000 | len(blk)) + bytes(8) + head
data = data.ljust(start, b'\0') + ents + body + blk + vport.ljust(200, b'\0')
with open(sys.argv[1], 'wb') as f:
    f.write(data)

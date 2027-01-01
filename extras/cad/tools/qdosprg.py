#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 Alvaro Alea
"""
qdosprg.py - an image that knows its address -> a file of QDOS that runs anywhere

The source is assembled at three addresses; the longs that move with it are its
relocations. A stub, that runs at any address, corrects them before it goes on.
"""
import os
import re
import struct
import subprocess
import sys

VASM = os.environ.get('VASM', 'vasmm68k_mot')
BASES = (0x41000, 0x53000, 0x65000)


def vasm(src, out, incs=(), defs=None, listing=None):
    cmd = [VASM, '-quiet', '-m68000', '-Fbin', '-no-opt', '-nowarn=51', '-o', out]
    for i in incs:
        cmd += ['-I', i]
    cmd += ['-D%s=%d' % d for d in (defs or {}).items()]
    if listing:
        cmd += ['-L', listing, '-Lnf']
    r = subprocess.run(cmd + [src], capture_output=True, text=True)
    if r.returncode or not os.path.exists(out):
        sys.stderr.write((r.stdout + r.stderr)[:6000])
        raise SystemExit('vasm failed on ' + src)


def symbols(listing):
    s = {}
    for l in open(listing, errors='replace'):
        m = re.match(r'^(\S+)\s+[A-Z]:([0-9A-Fa-f]+)$', l.strip())
        if m:
            s[m.group(1)] = int(m.group(2), 16)
        m = re.match(r'^([0-9A-Fa-f]{8}) [A-Z]+ (\S+)$', l.strip())
        if m:
            s[m.group(2)] = int(m.group(1), 16)
    return s


def relocations(images):
    """offsets of the longs that move with the base; images = [(base, bytes)...]"""
    b0, i0 = images[0]
    if any(len(i) != len(i0) for b, i in images):
        raise SystemExit('the size depends on the base')
    offs, k = [], 0
    while k < len(i0):
        if all(i[k] == i0[k] for b, i in images):
            k += 1
            continue
        for s in (k & ~1, (k & ~1) - 2):
            if s < 0 or s + 4 > len(i0) or (offs and s < offs[-1] + 4):
                continue
            v = struct.unpack_from('>L', i0, s)[0]
            if all((struct.unpack_from('>L', i, s)[0] - v) & 0xFFFFFFFF == b - b0 for b, i in images):
                offs.append(s)
                k = s + 4
                break
        else:
            raise SystemExit('byte +%X moves with the base but is not a long' % k)
    return offs


def table(offs):
    """long: words that follow. Each word: distance from the one before, 0 = $FFFE and go on"""
    words, prev = [], 0
    for o in offs:
        gap = o - prev
        while gap > 0xFFFE:
            words.append(0)
            gap -= 0xFFFE
        words.append(gap)
        prev = o
    # (0 at the first one would be a long gap: an image does not start with an address)
    return struct.pack('>L', len(words)) + struct.pack('>%dH' % len(words), *words)


def build(src, stub, out, tmp, incs=(), mapf=None, cut=None):
    """cut: label where the zeroed variables start, that do not go in the file.
    Returns (length of the image, symbols from its start)"""
    images = []
    for b in BASES:
        f = os.path.join(tmp, 'at%x.bin' % b)
        vasm(src, f, incs, {'IMG_BASE': b}, os.path.join(tmp, 'image.lst') if b == BASES[0] else None)
        images.append((b, open(f, 'rb').read()))
    syms = {k: v - BASES[0] for k, v in symbols(os.path.join(tmp, 'image.lst')).items()}
    if cut:
        images = [(b, i[:syms[cut]]) for b, i in images]
    offs = relocations(images)
    image = images[0][1]
    with open(os.path.join(tmp, 'image.bin'), 'wb') as f:
        f.write(image + b'\0' * (-len(image) % 4))
    with open(os.path.join(tmp, 'reloc.bin'), 'wb') as f:
        f.write(table(offs))
    defs = {'IMG_BASE': BASES[0], 'IMG_LEN': len(image)}
    defs.update({'S_' + k: v for k, v in syms.items() if k in ('bss_start', 'stack_top', 'prog_end')})
    vasm(stub, out, [tmp] + list(incs), defs)
    if mapf:
        with open(mapf, 'w') as f:
            for k, v in sorted(syms.items(), key=lambda x: x[1]):
                f.write('%s %x\n' % (k, v & 0xFFFFFFFF))
    print('%s: %d bytes, %d relocations' % (os.path.basename(out), os.path.getsize(out), len(offs)))
    return len(image), syms

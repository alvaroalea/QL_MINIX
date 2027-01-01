#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 Alvaro Alea
"""
build.py - CAD.68K and its CP/M disk (B:), build/cad.img (in QL_CPM68K, build/cad/cad.img).
The drawing of the QL is in another disk, cadql.img

The program is C (c68) and 68000 (vasm), built with gem/tools/mkgem.py of QL_CPM68K
(cpm68k.py finds it). The mouse drivers are the ones of GEM (gem/src/mouse).
Everything in samples/ goes to the disks.
"""
import math
import os
import re
import shutil
import subprocess
import sys

from cpm68k import OUT, TOP

HERE = os.path.dirname(os.path.abspath(__file__))
CAD = os.path.dirname(HERE)
SRC = os.path.join(CAD, 'src')
GEM = os.path.join(TOP, 'gem')
sys.path.insert(0, os.path.join(GEM, 'tools'))
import cpmprg  # noqa: E402
import mkfnt  # noqa: E402

# driver, source in gem/src/mouse, definitions (the same as in gem/tools/build.py)
MICE = (('QIMI', 'qimi', ()), ('QIMSI', 'qimsi', ()),
        ('SER1MSYS', 'serial', ('PORT=0', 'MSYS=1')), ('SER2MSYS', 'serial', ('PORT=1', 'MSYS=1')),
        ('SER1MICR', 'serial', ('PORT=0', 'MSYS=0')), ('SER2MICR', 'serial', ('PORT=1', 'MSYS=0')))
FONTS = (('SIMPLEX', 'rowmans.jhf'), ('COMPLEX', 'timesr.jhf'))
SOURCES = ('cpm', 'cmds', 'ui', 'view', 'db', 'geom', 'draw', 'edit', 'attr', 'hatch', 'dim', 'dxf', 'dwg', 'plot', 'util')

README = """CAD for CP/M-68K on the Sinclair QL
===================================

  CAD            the main menu
  CAD COLUMBIA   a drawing: NAME.DXF or, if there is not one, NAME.DWG

It reads ASCII DXF and the DWG files of Release 10 (AC1006); it saves DXF.
PLOT draws in HPGL, on a plotter (LST:) or in a .PLT file.

It is used like AutoCAD Release 10: commands with the keyboard, points with the
mouse (left button: pick, right button: ENTER) or as x,y  @dx,dy  @dist<angle.
HELP lists the commands. ^C or ESC cancel, F1 shows the text, and QUIT or END leave.

It needs 640K of RAM (a TPA of 440K), and 768K for QL.DXF.

The mouse is the one of MOUSE.SYS, at first the QIMI. For another one, once:

  PIP B:MOUSE.SYS=B:QIMSI.MOU

  QIMI.MOU       QIMI               QIMSI.MOU      QIMSI (PS/2)
  SER1MICR.MOU   Microsoft, SER1    SER2MICR.MOU   Microsoft, SER2
  SER1MSYS.MOU   Mouse Systems,     SER2MSYS.MOU   Mouse Systems,
                 SER1                              SER2

Without a mouse the cursor keys move the cross (with SHIFT, faster) and ENTER picks.

5X8.FNT is the letter of the screen, a font of GEM. Without it, or with a GSX that cannot
load it, the letter of the console is used and the drawing area is smaller.

ACAD.PAT has the patterns of HATCH: it can be changed or replaced.

Fonts: SIMPLEX.SHX (sans serif) and COMPLEX.SHX (serif); the STYLE command chooses.
They come from the Hershey Fonts, which were originally created by Dr. A. V. Hershey
while working at the U. S. National Bureau of Standards.
"""


def out(n):
    return os.path.join(OUT, n)


def run(*a):
    subprocess.run([sys.executable] + list(a), check=True)


def asm_source():
    """cadasm.s with its tables inside (vasm only looks in gem/src/cpm)"""
    sin = ''.join('        dc.w    %d\n' % round(16384 * math.sin(math.pi / 2 * i / 256)) for i in range(257))
    text = open(os.path.join(SRC, 'cadasm.s')).read()
    for name, inc in (('sintab.inc', sin),):
        mark = 'include "%s"' % name
        if text.count(mark) != 1:
            raise SystemExit('cadasm.s: ' + mark)
        text = text.replace(mark, '\n' + inc)
    with open(out('cadasm.s'), 'w') as f:
        f.write(text)
    return out('cadasm.s')


def font5x8():
    """5X8.FNT, a font of GEM: loaded in GSX by the CAD"""
    rows = [[format(int(h, 16) >> 3, '05b') for h in re.findall(r'\$(..)', l)]
            for l in open(os.path.join(CAD, 'fonts', 'font5x8.inc')) if 'dc.b' in l]
    data = bytearray(mkfnt.build('5x8', 58, 8, {32 + i: g for i, g in enumerate(rows)}, 6, 1, last=127))
    data[42:44] = b'\0\5'                       # ascent: the capitals have 6 rows, the last is the base line
    data[66:68] = b'\0\10'                      # one width (the box of mkfnt, not used, is narrower)
    return bytes(data)


def samples():
    """the drawings and the scripts of the disk"""
    return [os.path.join(CAD, d, n) for d in ('samples', 'sheets') for n in sorted(os.listdir(os.path.join(CAD, d)))]


def main():
    os.makedirs(OUT, exist_ok=True)
    files = [out('CAD.68K')]
    run(os.path.join(GEM, 'tools', 'mkgem.py'), '-o', out('CAD.68K'),
        *[os.path.join(SRC, s + '.c') for s in SOURCES],
        os.path.join(SRC, 'cadfp.s'), os.path.join(SRC, 'cpm.s'), asm_source(), '-I', SRC, '--stack', '16000', '--map', out('cad.map'))
    for name, src, defs in MICE:
        cpmprg.build(os.path.join(GEM, 'src', 'mouse', src + '.s'), out(name + '.MOU'),
                     [os.path.join(GEM, 'src', 'mouse'), os.path.join(GEM, 'src', 'cpm')], defs)
    shutil.copy(out('QIMI.MOU'), out('MOUSE.SYS'))
    files += [out('MOUSE.SYS')] + [out(m[0] + '.MOU') for m in MICE]
    with open(out('5X8.FNT'), 'wb') as f:
        f.write(font5x8())
    files.append(out('5X8.FNT'))
    for name, src in FONTS:
        run(os.path.join(HERE, 'mkshx.py'), os.path.join(CAD, 'fonts', src), out(name + '.SHX'), name)
        files.append(out(name + '.SHX'))
    for p in samples():
        n = os.path.basename(p)
        data = open(p, 'rb').read().replace(b'\r', b'').replace(b'\n', b'\r\n')
        with open(out(n), 'wb') as f:
            f.write(data)
        files.append(out(n))
    with open(out('README.TXT'), 'wb') as f:
        f.write(README.replace('\n', '\r\n').encode())
    files.append(out('README.TXT'))
    big = [out('QL.DXF'), out('QL.SCR')]        # (they do not fit with the program)
    for img, names in ((out('cad.img'), [f for f in files if f not in big]), (out('cadql.img'), big)):
        if os.path.exists(img):
            os.remove(img)
        run(os.path.join(TOP, 'tools', 'cpmdisk.py'), 'new', img, *names)
        run(os.path.join(TOP, 'tools', 'cpmdisk.py'), 'ls', img)


if __name__ == '__main__':
    main()

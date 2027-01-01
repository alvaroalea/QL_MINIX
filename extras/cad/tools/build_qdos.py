#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 Alvaro Alea
"""
build_qdos.py - the CAD for QDOS and its disk, build/qdos/acad-qdos.img

  CAD_exe    the same program as in CP/M, with src/qdos.c and src/qdos.s for src/cpm.*
  GSX_rext   GSX and the mouse, resident (gsxq): the GSX of the BIOS of QL_CPM68K
  BOOT       SuperBASIC, starts them: qdos/BOOT, as it is

From QL_CPM68K (cpm68k.py finds it): libgem, src/gsx.s and tools/mkqldisk.py.
"""
import os
import re
import shutil
import subprocess
import sys
import tempfile

import qdosprg
from build import FONTS, SOURCES, asm_source, font5x8, samples
from cpm68k import CAD, OUT, TOP

SRC = os.path.join(CAD, 'src')
GSXQ = os.path.join(CAD, 'gsxq')
GEM = os.path.join(TOP, 'gem')
LIB = os.path.join(GEM, 'src', 'libgem')
DIR = os.path.join(OUT, 'qdos')
STACK = 16000
PARAM = 1024            # above the program: what EXEC leaves on the stack
DEF_RE = re.compile(r'^(_[A-Za-z0-9_]+|\.[XY][a-z0-9]+):', re.M)
REF_RE = re.compile(r'(?<![A-Za-z0-9_])(_[A-Za-z][A-Za-z0-9_]*|\.[XY][a-z0-9]+)')

BOOT = open(os.path.join(CAD, 'qdos', 'BOOT')).read()

README = """CAD for QDOS on the Sinclair QL
===============================

BOOT starts it. It needs 640K of memory at least.

It reads ASCII DXF and the DWG files of Release 10 (AC1006); it saves DXF.
PLOT draws in HPGL, on a plotter (SER2) or in a file.

It is used like AutoCAD Release 10: commands with the keyboard, points with the
mouse (left button: pick, right button: ENTER) or as x,y  @dx,dy  @dist<angle.
HELP lists the commands. ESC cancels, F1 shows the text, and QUIT or END leave.

The mouse is chosen in BOOT, line 150:

  MOUSE_QIMSI   MOUSE_QIMI   MOUSE_THOR   MOUSE_ICE   MOUSE_OFF

Without a mouse the cursor keys move the cross (with SHIFT, faster) and ENTER picks.

The files are flp1_NAME_dxf. Without a device it is the one of DATA_USE (and of
PROG_USE, for the fonts), or flp1_ if there is no Toolkit II.

GSX_rext is resident: the screen (GSX, of Digital Research) and the mouse for the
programs that want them. It can also be loaded with LRESPR.

ACAD_pat has the patterns of HATCH: it can be changed or replaced.

Fonts: SIMPLEX_shx (sans serif) and COMPLEX_shx (serif); the STYLE command chooses.
They come from the Hershey Fonts, which were originally created by Dr. A. V. Hershey
while working at the U. S. National Bureau of Standards.
"""


def out(n):
    return os.path.join(DIR, n)


def compile_c(src, dst, incs):
    """c68 with an int of 16 bits: src.c -> assembly"""
    with tempfile.TemporaryDirectory(prefix='cadc') as d:
        c = shutil.copy(src, d)
        r = subprocess.run(['qcc', '-Qint=16'] + ['-I' + i for i in incs] + ['-S', c],
                           capture_output=True, text=True, stdin=subprocess.DEVNULL, cwd=d)
        s = c[:-2] + '.s'
        if not os.path.exists(s) or 'rror' in r.stdout + r.stderr:
            sys.stderr.write(r.stdout + r.stderr)
            raise SystemExit('c68 failed on ' + src)
        shutil.copy(s, dst)


def symbols(path):
    """(defined, used) names of an assembly file"""
    text = open(path).read()
    refs = set()
    for line in text.split('\n'):
        if line.strip().startswith(('!', ';', '.extern', '.globl')):
            continue
        refs.update(REF_RE.findall(re.sub(r'^[_.]\w+:', '', line).split(';')[0]))
    return set(DEF_RE.findall(text)), refs


def library(files):
    """the modules of libgem that the files need: mathematics, floating point"""
    cache = out('lib')
    os.makedirs(cache, exist_ok=True)
    src = os.path.join(LIB, 'src')
    mods = []
    for f in sorted(os.listdir(src)):
        p = os.path.join(src, f)
        if f.startswith(('m_', 'errno', 'fp')) and f.endswith('.c'):
            s = os.path.join(cache, f[:-2] + '.s')
            if not os.path.exists(s) or os.path.getmtime(s) < os.path.getmtime(p):
                compile_c(p, s, [os.path.join(LIB, 'include'), src])
            mods.append((s,) + symbols(s))
        elif f == 'fpglue.s':
            mods.append((p,) + symbols(p))
    have, need, extra = {'_bigbuf'}, set(), []
    for f in files:
        d, r = symbols(f)
        have |= d
        need |= r
    while need - have:
        n = min(need - have)
        m = [x for x in mods if n in x[1]]
        if m:
            extra.append(m[0][0])
            have |= m[0][1]
            need |= m[0][2]
        elif n.startswith('.X'):                # (in rtl.s, or vasm will say it)
            have.add(n)
        else:
            raise SystemExit('undefined: ' + n)
    return extra


def program(tmp):
    files = []
    for s in ('qdos',) + tuple(s for s in SOURCES if s != 'cpm'):
        files.append(os.path.join(tmp, s + '_.s'))
        compile_c(os.path.join(SRC, s + '.c'), files[-1], [SRC])
    files += [os.path.join(SRC, 'qdos.s'), os.path.join(SRC, 'cadfp.s'), asm_source()]
    # the run time: our start, and the arithmetic of libgem
    rtl = os.path.join(tmp, 'rtl.s')
    text = open(os.path.join(LIB, 'src', 'rtl.s')).read()
    mark = '; ---- 32 bit multiplication'
    if text.count(mark) != 1:
        raise SystemExit('rtl.s: ' + mark)
    with open(rtl, 'w') as f:
        f.write(open(os.path.join(SRC, 'qrtl.s')).read() + mark + text.split(mark)[1])
    files += library(files + [rtl])
    prog = os.path.join(tmp, 'prog.s')
    subprocess.run([sys.executable, os.path.join(GEM, 'tools', 'c68asm.py'), prog, rtl] + files, check=True,
                   env=dict(os.environ, C68ASM_STACK=str(STACK), C68ASM_BSS='0'))
    img = os.path.join(tmp, 'img.s')
    with open(img, 'w') as f:
        f.write('        org     IMG_BASE\n' + open(prog).read() +
                '        ifeq bss_start\n        endc\n        ifeq prog_end\n        endc\n')    # (to have them in the list)
    n, syms = qdosprg.build(img, os.path.join(SRC, 'qjob.s'), out('CAD_exe'), tmp, [GSXQ], out('cad.map'), 'bss_start')
    return syms['prog_end'] - n + PARAM


def main():
    os.makedirs(DIR, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='cadq') as tmp:
        qdosprg.build(os.path.join(GSXQ, 'gsxrext.s'), os.path.join(GSXQ, 'gsxstub.s'), out('GSX_rext'),
                      tmp, [GSXQ, os.path.join(TOP, 'src')], out('gsx.map'))
        space = program(tmp)
    with open(out('CAD_exe.space'), 'w') as f:  # (for test_qdos.py)
        f.write('%d' % space)
    room = re.search(r'RESPR\((\d+)\)', BOOT)
    if room and int(room.group(1)) < os.path.getsize(out('GSX_rext')):
        raise SystemExit('qdos/BOOT: RESPR(%s) is too small for GSX_rext, %d bytes' %
                         (room.group(1), os.path.getsize(out('GSX_rext'))))
    text = {'BOOT': BOOT, 'README_txt': README}
    files = ['%s=CAD_exe:exec=%d' % (out('CAD_exe'), space), out('GSX_rext')]
    with open(out('5x8_fnt'), 'wb') as f:
        f.write(font5x8())
    files.append(out('5x8_fnt'))
    for name, src in FONTS:
        subprocess.run([sys.executable, os.path.join(CAD, 'tools', 'mkshx.py'), os.path.join(CAD, 'fonts', src),
                        out(name + '_shx'), name], check=True)
        files.append(out(name + '_shx'))
    for p in samples():
        text[os.path.basename(p).replace('.', '_').lower()] = open(p, encoding='latin1', newline='').read()
    for n, t in text.items():
        with open(out(n), 'w', encoding='latin1', newline='') as f:
            f.write(t.replace('\r', ''))
        files.insert(0 if n == 'BOOT' else len(files), out(n))
    subprocess.run([sys.executable, os.path.join(TOP, 'tools', 'mkqldisk.py'), out('acad-qdos.img'), 'CAD'] + files,
                   check=True)


if __name__ == '__main__':
    main()

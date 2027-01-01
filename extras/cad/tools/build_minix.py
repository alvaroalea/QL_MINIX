#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 Alvaro Alea
"""
build_minix.py - cad for Minix/QL, in a window of MGR: $CADOUT/usr/bin/cad and $CADOUT/usr/lib/cad

ql/build_cad.sh of QL_MINIX runs it, with MINIX (the directory of QL_MINIX) and CADOUT (where the result
goes). See ql/doc/CAD.md there. The program is linked with its ql/tools/mgrcc (GCC and vasm).

Only minix.c is compiled with GCC. The rest is compiled with c68 (qcc -Qint=16), as in CP/M and QDOS: with an int
of 16 bits GCC also makes of 16 bits the difference of two pointers and what is added to one, so a drawing
or a list of more than 32K would be spoiled, without a word. minixrt.s joins them.
CADHEAP: bytes for the stack and the drawing; a program of Minix gets them when it starts.
"""
import math
import os
import re
import shutil
import subprocess
import sys
import tempfile

CAD = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(CAD, 'src')
MINIX = os.environ.get('MINIX') or os.path.expanduser('~/src/QL_MINIX')
OUT = os.path.abspath(os.environ.get('CADOUT') or os.path.join(CAD, 'build', 'minix'))
LIB = os.path.join(OUT, 'usr', 'lib', 'cad')
HEAP = os.environ.get('CADHEAP', '0x60000')
SOURCES = ('cmds', 'ui', 'view', 'db', 'geom', 'draw', 'edit', 'attr', 'hatch', 'dim', 'dxf', 'dwg', 'plot', 'util')
FONTS = (('simplex', 'rowmans.jhf'), ('complex', 'timesr.jhf'))


def helpers(t):
    """the routines that c68 calls: .Xlmul, .Ydfadd -> _X_lmul, _Y_dfadd (names for all the files)"""
    return re.sub(r'\.([XY])([a-z\\])', r'_\1_\2', t)


def string(s):
    """the bytes of the body of a string of c68"""
    esc = {'n': 10, 't': 9, 'r': 13, 'b': 8, 'f': 12, '\\': 92, '"': 34, "'": 39}
    return [int(o, 8) & 255 if o else int(x, 16) & 255 if x else esc.get(e, ord(e or ' ')) if e else ord(c)
            for o, x, e, c in re.findall(r'\\([0-7]{1,3})|\\x([0-9a-fA-F]+)|\\(.)|(.)', s, re.S)]


def compile_c68(name, tmp):
    """src/name.c -> name.s, in the syntax of vasm"""
    for f in os.listdir(SRC):
        if f.endswith('.h') or f == name + '.c':
            shutil.copy(os.path.join(SRC, f), tmp)
    r = subprocess.run(['qcc', '-Qint=16', '-I.', '-S', name + '.c'], cwd=tmp, capture_output=True, text=True,
                       stdin=subprocess.DEVNULL)
    s = os.path.join(tmp, name + '.s')
    if not os.path.exists(s) or 'rror:' in r.stdout + r.stderr:
        raise SystemExit('build_minix: c68: ' + r.stdout + r.stderr)
    out = []
    for line in open(s, encoding='latin-1'):
        line = line.rstrip('\n')
        if line.startswith('!') or not line.strip():
            continue
        if not line[0].isspace():
            out.append(line)
            continue
        op, _, args = line.strip().partition('\t') if '\t' in line.strip() else line.strip().partition(' ')
        args = args.strip()
        if op != '.ascii':
            args = re.sub(r'\b0x([0-9a-fA-F]+)', r'$\1', args)
        if op == '.sect':
            out.append('        section ' + {'.rom': '.data'}.get(args, args))
        elif op == '.align':
            out.append('        even')
        elif op in ('.extern', '.globl', '.define'):
            pass
        elif op == '.space':
            out.append('        ds.b    ' + args)
        elif op == '.ascii':
            b = string(args[1:-1])
            out += ['        dc.b    ' + ','.join(map(str, b[i:i + 16])) for i in range(0, len(b), 16)]
        elif op in ('.data1', '.data2', '.data4'):
            out.append('        dc.%s    %s' % ({'1': 'b', '2': 'w', '4': 'l'}[op[-1]], helpers(args)))
        elif op == 'pea' and re.fullmatch(r'-?(\$[0-9a-fA-F]+|\d+)', args):
            out.append('        move.l  #%s,-(a7)' % args)
        else:
            out.append('        %s    %s' % (op, helpers(args)))
    return write(name + '.s', '\n'.join(out) + '\n')


def write(name, text):
    with open(os.path.join(OUT, name), 'w', encoding='latin-1') as f:
        f.write(text)
    return os.path.join(OUT, name)


def asm_source():
    """cadasm.s with its table inside (as in build.py)"""
    text = open(os.path.join(SRC, 'cadasm.s')).read()
    mark = 'include "sintab.inc"'
    if text.count(mark) != 1:
        raise SystemExit('cadasm.s: ' + mark)
    sin = ''.join('        dc.w    %d\n' % round(16384 * math.sin(math.pi / 2 * i / 256)) for i in range(257))
    return write('cadasm.s', text.replace(mark, '\n' + sin))


def font5x8():
    """the letter of the screen, as a font of MGR: 6 bytes (type, width, height, base line, how many, the first)
    and the letters side by side, row by row, in rows of 32 bits"""
    rows = [[int(h, 16) >> 3 for h in re.findall(r'\$(..)', l)]
            for l in open(os.path.join(CAD, 'fonts', 'font5x8.inc')) if 'dc.b' in l]
    rows += [[0] * 8] * (96 - len(rows))
    data = bytes([0o30, 5, 8, 1, 96, 32])
    for y in range(8):
        data += int(''.join(format(g[y], '05b') for g in rows), 2).to_bytes(60, 'big')
    return data


def main():
    shutil.rmtree(os.path.join(OUT, 'usr'), ignore_errors=True)
    os.makedirs(LIB)
    os.makedirs(os.path.join(OUT, 'usr', 'bin'))
    with tempfile.TemporaryDirectory() as tmp:
        files = [compile_c68(n, tmp) for n in SOURCES]
    files += [write(n, helpers(open(os.path.join(SRC, n)).read())) for n in ('cadfp.s', 'minixrt.s')] + [asm_source()]
    # c68 does not keep d2; the library of MGR has sin, atan2...
    subprocess.run([os.path.join(MINIX, 'ql', 'tools', 'mgrcc'), '-o', os.path.join(OUT, 'usr', 'bin', 'cad'),
                    '-O', os.path.join(OUT, 'obj'), '-s', HEAP, '-I', SRC, '-f', '-fcall-used-d2',
                    os.path.join(SRC, 'minix.c'), os.path.join(MINIX, 'ql', 'build', 'mgr', 'obj_cli', 'lib_math.o')]
                   + files, check=True)
    with open(os.path.join(LIB, '5x8.fnt'), 'wb') as f:
        f.write(font5x8())
    for name, src in FONTS:
        subprocess.run([sys.executable, os.path.join(CAD, 'tools', 'mkshx.py'), os.path.join(CAD, 'fonts', src),
                        os.path.join(LIB, name + '.shx'), name.upper()], check=True)
    for d in ('samples', 'sheets'):
        for n in sorted(os.listdir(os.path.join(CAD, d))):
            with open(os.path.join(CAD, d, n), 'rb') as f:
                data = f.read().replace(b'\r', b'')
            with open(os.path.join(LIB, n.lower()), 'wb') as f:
                f.write(data)


if __name__ == '__main__':
    try:
        main()
    except subprocess.CalledProcessError as e:
        raise SystemExit('build_minix: ' + str(e))

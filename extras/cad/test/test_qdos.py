#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 Alvaro Alea
"""
test_qdos.py [--rom ROM] [--tk2 trump|rom|none] [--ram K] [NAME...] - the CAD for QDOS in sQLux (make test-qdos)

The tests of test_cad.py, with the same results: each *.SCR has to give its *.DXF, and
then the DWG and the plot to a file. sQLux is run by its tools/sqlux-run.py, without a
window: SQLUX_DIR says where it is (../sQLux-mcp). Each one starts from BOOT.
Toolkit II: the one of the Trump Card, its own ROM, or none (and the disks of sQLux).
"""
import os
import struct
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
CAD = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(CAD, 'tools'))
from build_qdos import BOOT  # noqa: E402
from cpm68k import OUT, TOP  # noqa: E402
from test_cad import SHEET, TPL  # noqa: E402

SQLUX = os.environ.get('SQLUX_DIR', os.path.join(os.path.dirname(CAD), 'sQLux-mcp'))
Q = os.path.join(OUT, 'qdos')
TK2 = {'trump': 'MOUSE = QIMSI\nTRUMPROM = tc219.bin', 'none': 'MOUSE = QIMSI\nBOOT_DEVICE = FLP1',
       'rom': 'MOUSE = QIMI\nROMIM = TK232.rom\nBOOT_DEVICE = FLP1'}      # (a QIMSI has that port)
tk2 = 'trump'
ram = 768                               # RAMTOP, in K, is the RAM + 128: a QL with 640K
INI = """SYSROM = %s
ROMDIR = %s/build/roms/
%s
RAMTOP = %d
SPEED = 16
SOUND = 0
SKIP_BOOT = 1
FAST_STARTUP = 1
DEVICE = FLP1,%s,qdos-native
"""


def files(path):
    """{name: data} of a QDOS disk of 720K"""
    img = open(path, 'rb').read()

    def group(g):
        r = b''
        for ls in range(g * 3, g * 3 + 3):
            cyl, rem = divmod(ls, 18)
            t = img[40 + rem]
            r += img[((cyl * 2 + (t >> 7)) * 9 + ((t & 0x7F) + 5 * cyl) % 9) * 512:][:512]
        return r
    m = group(0)
    where = {}
    for g in range(480):
        a, b, c = m[96 + 3 * g:99 + 3 * g]
        where[(a << 4 | b >> 4, (b & 15) << 8 | c)] = g

    def read(n, size):
        return b''.join(group(where[n, b]) for b in range((size + 1535) // 1536))[:size]
    size = struct.unpack_from('>HH', m, 34)
    d = read(0, size[0] * 512 + size[1])
    r = {}
    for k in range(64, len(d), 64):
        n, ln = struct.unpack_from('>L', d, k)[0], struct.unpack_from('>H', d, k + 14)[0]
        if n and 0 < ln <= 36:
            r[d[k + 16:k + 16 + ln].decode('latin1').lower()] = read(k // 64, n)[64:]
    return r


def lines(data):
    return data.split(b'\x1a')[0].replace(b'\r', b'').decode('latin1').split('\n')


def session(rom, keys, script, more, get, limit=300):
    """BOOT, the keys, the script (that has to leave the program), and the file that it leaves"""
    with tempfile.TemporaryDirectory(prefix='cadqt') as t:
        img = os.path.join(t, 'f.img')
        boot = BOOT + '200 SAVE flp1_done\n'
        add = {'BOOT': boot.encode(), 't_scr': script.encode()}
        add.update(more)
        arg = []
        for n, data in add.items():
            with open(os.path.join(t, n), 'wb') as f:
                f.write(data)
            arg.append(os.path.join(t, n))
        space = os.path.join(Q, 'CAD_exe.space')
        arg.append('%s=CAD_exe:exec=%s' % (os.path.join(Q, 'CAD_exe'), open(space).read()))
        arg += [os.path.join(Q, n) for n in ('GSX_rext', 'SIMPLEX_shx', 'COMPLEX_shx', '5x8_fnt', 'acad_pat')]
        subprocess.run([sys.executable, os.path.join(TOP, 'tools', 'mkqldisk.py'), img, 'TEST'] + arg, check=True,
                       stdout=subprocess.DEVNULL)
        ini = os.path.join(t, 't.ini')
        with open(ini, 'w') as f:
            f.write(INI % (rom, SQLUX, TK2[tk2], ram, img))
        p = subprocess.Popen([sys.executable, os.path.join(SQLUX, 'tools', 'sqlux-run.py'), '--cwd', t, '-f', ini,
                              '--log', os.path.join(t, 'log'), '--stdin'], stdin=subprocess.PIPE,
                             stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)

        def step(s):
            p.stdin.write(s + '\n')
            p.stdin.flush()
            r = p.stdout.readline().strip()
            if r != 'ok':
                raise SystemExit('sqlux-run: %s: %s' % (s, r))
        step('wait:%d' % (14 + ram // 1000 * 2))
        for k in keys + ['SCRIPT T']:
            step('type:' + k)
            step('key:enter:0.1:2')
        end = time.time() + limit
        r = {}
        while time.time() < end and 'done' not in r:
            step('wait:1')
            try:
                r = files(img)
            except (KeyError, struct.error):    # (half written)
                r = {}
        if os.environ.get('SHOT'):
            step('shot:' + os.environ['SHOT'])
        p.stdin.close()
        p.wait()
        return lines(r[get]) if 'done' in r and get in r else []


def main():
    global tk2, ram
    args = sys.argv[1:]
    if '--tk2' in args:
        tk2 = args.pop(args.index('--tk2') + 1)
        args.remove('--tk2')
    if '--ram' in args:
        ram = int(args.pop(args.index('--ram') + 1))
        args.remove('--ram')
    rom = 'Minerva_1.98a1.bin'
    if '--rom' in args:
        rom = args.pop(args.index('--rom') + 1)
        args.remove('--rom')
    bad = 0

    def check(name, f, ref):
        nonlocal bad
        if args and name not in args:
            return
        t = time.time()
        got = f()
        ok = len(got) > 10 and got == lines(open(ref, 'rb').read())
        bad += not ok
        print('%-10s %s (%d s)' % (name, 'ok' if ok else 'FAILED', time.time() - t), flush=True)
        if not ok and os.environ.get('KEEP'):
            open(os.path.join(os.environ['KEEP'], name + '.out'), 'w').write('\n'.join(got))

    end = 'SAVE\nRESULT\nQUIT\nY\n0\n'
    for d in (os.path.join(CAD, 'samples'), os.path.join(CAD, 'sheets'), HERE):
        for n in sorted(os.listdir(d)):
            if n.endswith('.SCR'):
                src = open(os.path.join(d, n)).read() + (SHEET if d.endswith('sheets') else '')
                check(n[:-4], lambda: session(rom, ['1', 'TEST'], src + end, {'tpl_txt': TPL}, 'result_dxf'),
                      os.path.join(HERE if d.endswith('sheets') else d, n[:-4] + '.DXF'))
    with tempfile.TemporaryDirectory(prefix='cadqt') as t:
        p = os.path.join(t, 'D.DWG')
        subprocess.run([sys.executable, os.path.join(HERE, 'mkdwg.py'), p], check=True)
        dwg = open(p, 'rb').read()
    check('DWG', lambda: session(rom, ['2', 'D'], end, {'d_dwg': dwg}, 'result_dxf'), os.path.join(HERE, 'DWG.DXF'))
    dxf = open(os.path.join(CAD, 'samples', 'PLATE.DXF'), 'rb').read()
    check('PLOT', lambda: session(rom, ['2', 'PLATE'],
                                  'PLOT L Y Y M 5,5 A4 N 0.3 8 1=0.1 RESULT\nQUIT\nY\n0\n', {'plate_dxf': dxf}, 'result_plt'),
          os.path.join(HERE, 'PLATE.PLT'))
    sys.exit(1 if bad else 0)


if __name__ == '__main__':
    main()

#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 Alvaro Alea
"""
test_cad.py [--update] - CAD.68K in the emulator (make test)

Each *.SCR (here and in samples) is run as a SCRIPT in a new drawing, and what SAVE writes is
compared with the *.DXF next to it (--update writes them: look at the changes!). Then a DWG
with 2D entities (mkdwg.py) is read and saved, and PLATE is plotted to a file and to LST: (SER2),
which have to be the same HPGL as in PLATE.PLT. PLATE is also drawn without 5X8.FNT.
"""
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
CAD = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(CAD, 'tools'))
from cpm68k import OUT, TOP  # noqa: E402

ROM = os.environ.get('QLROM', os.path.expanduser('~/kicad/QL_Ordago/ref/Minerva_1.98a1.bin'))
DISK = os.path.join(TOP, 'tools', 'cpmdisk.py')

SHEET = 'Test sheet\nT-001\n' + '\n' * 10     # the title and the number; the rest as it is
TPL = b'BL:NAME C008000\r\nBL:NUMBER N004000\r\nBL:X N010002\r\nNAME C010000\r\nPRICE N008002\r\n'  # for ATTEXT


def lines(data):
    return data.split(b'\x1a')[0].replace(b'\r', b'').decode('latin1').split('\n')


def session(keys, files, get, lst=None, font=True):
    """CAD.68K and these files in B:, the keys, and the file that it leaves (lst: SER2 goes there)"""
    with tempfile.TemporaryDirectory(prefix='cadtest') as t:
        img, end = os.path.join(t, 'b.img'), os.path.join(t, 'end.img')
        base = [os.path.join(OUT, n) for n in ('CAD.68K', 'MOUSE.SYS', 'SIMPLEX.SHX', 'COMPLEX.SHX', 'ACAD.PAT')
                + (('5X8.FNT',) if font else ())]
        for n, data in files:
            p = os.path.join(t, n)
            with open(p, 'wb') as f:
                f.write(data)
            base.append(p)
        subprocess.run([sys.executable, DISK, 'new', img] + base, check=True)
        s = 'disk 0 %s\ndisk 1 %s\nstart 0xF0000\nwait A> 8000\ntype B:\\nCAD\\n\nrun 40000\n' % (
            os.path.join(TOP, 'build', 'cpm68k_boot.img'), img)
        if lst:
            s = 'serpipe 2 cat > %s\n' % lst + s
        for k, ms in keys:
            s += 'type %s\nrun %d\n' % (k, ms)
        s += 'type QUIT\\nY\\n0\\n\nwait B> 400000\nsave 1 %s\n' % end        # (it comes back to CP/M)
        with open(os.path.join(t, 'run.txt'), 'w') as f:
            f.write(s)
        r = subprocess.run([os.path.join(TOP, 'emu', 'qlemu'), ROM, os.path.join(TOP, 'build', 'cpm68k_bin'),
                            os.path.join(t, 'run.txt')], capture_output=True, text=True)
        if 'RESULT: OK' not in r.stdout:
            return []
        out = os.path.join(t, 'out')
        if subprocess.run([sys.executable, DISK, 'get', end, get, out], capture_output=True).returncode:
            return []
        return lines(open(out, 'rb').read())


def near(a, b):
    """the same, but for the last decimal: the lines of a hatch come from its rounded boundary"""
    def eq(x, y):
        return x == y or ('.' in x + y and abs(float(x) - float(y)) < 1e-7)
    try:
        return len(a) == len(b) and all(eq(x, y) for x, y in zip(a, b))
    except ValueError:
        return False


def main():
    bad = 0

    def check(name, ok):
        nonlocal bad
        bad += not ok
        print('%-10s %s' % (name, 'ok' if ok else 'FAILED'))

    for d in (os.path.join(CAD, 'samples'), os.path.join(CAD, 'sheets'), HERE):
        for n in sorted(os.listdir(d)):
            if not n.endswith('.SCR'):
                continue
            src = open(os.path.join(d, n)).read()
            if d.endswith('sheets'):                # (they end asking for the title block)
                src += SHEET
            name = n[:-4]
            got = session([('1\\nTEST\\n', 3000), ('SCRIPT T\\n', 200000 + 40 * len(src)),
                           ('SAVE\\nRESULT\\n', 200000)],
                          [('T.SCR', src.replace('\n', '\r\n').encode()), ('TPL.TXT', TPL)], 'RESULT.DXF')
            ref = os.path.join(HERE if d.endswith('sheets') else d, name + '.DXF')
            if '--update' in sys.argv and got:
                with open(ref, 'w') as f:
                    f.write('\n'.join(got))
            check(name, bool(got) and os.path.exists(ref) and got == lines(open(ref, 'rb').read()))
    # the dimensions and the hatches, read again: nothing changes
    for name in ('DIM', 'HATCH'):
        ref = open(os.path.join(HERE, {'DIM': 'DIMEDIT'}.get(name, name) + '.DXF')).read()
        got = session([('2\\nD\\n', 200000), ('SAVE\\nRESULT\\n', 200000)], [('D.DXF', ref.replace('\n', '\r\n').encode())],
                      'RESULT.DXF')
        check(name + ' READ', len(got) > 1000 and near(got, ref.split('\n')))
    # what WBLOCK writes (only the blocks and layers in use, and the base point), and ATTEXT
    for name, scr, get in (('WBLOCK.DXF', 'BLOCKS', 'NUT.DXF'), ('ATTEXT.TXT', 'ATTR', 'EXT.TXT'), ('ATTEXT2.TXT', 'ATTR', 'EXT2.TXT')):
        src = open(os.path.join(HERE, scr + '.SCR')).read()
        got = session([('1\\nTEST\\n', 3000), ('SCRIPT T\\n', 200000)],
                      [('T.SCR', src.replace('\n', '\r\n').encode()), ('TPL.TXT', TPL)], get)
        ref = os.path.join(HERE, name)
        if '--update' in sys.argv and got:
            with open(ref, 'w') as f:
                f.write('\n'.join(got))
        check(name[:-4], bool(got) and got == lines(open(ref, 'rb').read()))
    # without 5X8.FNT all is done with the letter of the console: the view is
    # another one, the drawing is not
    src = open(os.path.join(CAD, 'samples', 'PLATE.SCR')).read()
    got = session([('1\\nTEST\\n', 3000), ('SCRIPT T\\n', 200000), ('SAVE\\nRESULT\\n', 20000)],
                  [('T.SCR', src.replace('\n', '\r\n').encode())], 'RESULT.DXF', font=False)
    ref = lines(open(os.path.join(CAD, 'samples', 'PLATE.DXF'), 'rb').read())
    ent = [x[x.index('ENTITIES'):] if 'ENTITIES' in x else [] for x in (got, ref)]
    check('NO FONT', len(ent[0]) > 100 and ent[0] == ent[1] and got != ref)
    with tempfile.TemporaryDirectory(prefix='cadtest') as t:
        p = os.path.join(t, 'D.DWG')
        subprocess.run([sys.executable, os.path.join(HERE, 'mkdwg.py'), p], check=True)
        got = session([('2\\nD\\n', 9000), ('SAVE\\nRESULT\\n', 20000)], [('D.DWG', open(p, 'rb').read())], 'RESULT.DXF')
        ref = os.path.join(HERE, 'DWG.DXF')
        if '--update' in sys.argv and got:
            with open(ref, 'w') as f:
                f.write('\n'.join(got))
        check('DWG', bool(got) and got == lines(open(ref, 'rb').read()))
    with tempfile.TemporaryDirectory(prefix='cadtest') as t:
        lst, ref = os.path.join(t, 'lst'), os.path.join(HERE, 'PLATE.PLT')
        data = open(os.path.join(CAD, 'samples', 'PLATE.DXF'), 'rb').read().replace(b'\n', b'\r\n')
        ask = 'PLOT L Y %s M 5,5 A4 N 0.3 8 1=0.1 %s\\n'
        got = session([('2\\nPLATE\\n', 9000), (ask % ('Y', 'RESULT'), 40000), (ask % ('N', ''), 90000)],
                      [('PLATE.DXF', data)], 'RESULT.PLT', lst)
        if '--update' in sys.argv and got:
            with open(ref, 'w') as f:
                f.write('\n'.join(got))
        check('PLOT', len(got) > 100 and got == lines(open(ref, 'rb').read()))
        check('PLOT LST:', len(got) > 100 and got == lines(open(lst, 'rb').read()))
    sys.exit(1 if bad else 0)


if __name__ == '__main__':
    main()

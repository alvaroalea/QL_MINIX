#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 Alvaro Alea
"""
test_minix.py [--ram K] [NAME...] [-NAME...] - the CAD for Minix in a window of MGR, in sQLux

The tests of test_cad.py and test_qdos.py: each *.SCR has to give its *.DXF, and then the DWG and the plot to
a file. All of them in one session, one after another. First, tools/build_minix.py.
MINIX is QL_MINIX (../QL_MINIX); WIN, an image of its ql/mkwin (ql/build/minix.win): a copy of it is used, with
the CAD just built and the tests inside. CADOUT is the one of build_minix.py. SHOT=FILE.png: the screen at the end.
The window is smaller than the screen of QDOS, and the DXF keeps the view: those lines are not compared.
"""
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
CAD = os.path.dirname(HERE)
ROOT = os.path.dirname(CAD)
MINIX = os.environ.get('MINIX') or os.path.join(ROOT, 'QL_MINIX')
WIN = os.environ.get('WIN') or os.path.join(MINIX, 'ql', 'build', 'minix.win')
OUT = os.environ.get('CADOUT') or os.path.join(CAD, 'build', 'minix')
SQLUX = os.environ.get('SQLUX_DIR') or os.path.join(ROOT, 'sQLux-mcp')

SHEET = 'Test sheet\nT-001\n' + '\n' * 10
TPL = 'BL:NAME C008000\nBL:NUMBER N004000\nBL:X N010002\nNAME C010000\nPRICE N008002\n'
END = 'SAVE\nresult\nQUIT\nY\n0\n'
INI = """SYSROM = Minerva_1.98a1.bin
ROMDIR = %s/build/roms
RAMTOP = %d
SPEED = 16
SOUND = 0
MOUSE = QIMI
SKIP_BOOT = 1
FAST_STARTUP = 1
BOOT_DEVICE = win1
DEVICE = win1,%s,qdos-fs
"""


def usr_at(img):
    """where the file minix_usr is in the disk (it is in one piece): the biggest file system"""
    best, k = (0, 0), img.find(b'\x13\x7f')
    while k >= 0:
        o = k - 1024 - 16
        if o >= 0:
            ni, nz, im, zm, first = struct.unpack_from('>5H', img, o + 1024)
            if ni and first == 2 + im + zm + (ni + 31) // 32 and nz > best[0]:
                best = (nz, o)
        k = img.find(b'\x13\x7f', k + 1)
    return best


class Fs:
    """to read a file system of Minix"""
    def __init__(self, img, at):
        self.d, self.at = img, at
        ni, nz, im, zm, self.first = struct.unpack_from('>5H', img, at + 1024)
        self.ino = at + (2 + im + zm) * 1024

    def zone(self, z):
        return self.d[self.at + z * 1024:self.at + z * 1024 + 1024] if z else bytes(1024)

    def inode(self, n):
        return struct.unpack_from('>HHLLBB9H', self.d, self.ino + (n - 1) * 32)

    def read(self, n):
        i = self.inode(n)
        size, z = i[2], list(i[6:13])
        if i[13]:
            z += struct.unpack('>512H', self.zone(i[13]))
        if i[14] and size > 519 * 1024:
            for k in struct.unpack('>512H', self.zone(i[14])):
                z += struct.unpack('>512H', self.zone(k))
        return b''.join(self.zone(k) for k in z[:(size + 1023) // 1024])[:size]

    def ls(self, n):
        d = self.read(n)
        return {d[k + 2:k + 16].rstrip(b'\0').decode('latin1'): struct.unpack_from('>H', d, k)[0]
                for k in range(0, len(d), 16) if d[k:k + 2] != b'\0\0' and d[k + 2:k + 4] not in (b'.\0', b'..')}

    def tree(self, n, to):
        os.makedirs(to, exist_ok=True)
        for name, i in self.ls(n).items():
            mode, p = self.inode(i)[0], os.path.join(to, name)
            if mode >> 12 == 4:
                self.tree(i, p)
            elif mode >> 12 == 8:
                with open(p, 'wb') as f:
                    f.write(self.read(i))
                os.chmod(p, 0o644 | mode & 0o111)


def lines(data):
    return data.split(b'\x1a')[0].replace(b'\r', b'').decode('latin1').split('\n')


def noview(l):
    """without what depends on the size of the window: $VIEWCTR, $VIEWSIZE"""
    r, k = [], 0
    while k < len(l):
        if l[k] in ('$VIEWCTR', '$VIEWSIZE'):
            k += 1
            while k + 1 < len(l) and l[k].strip() not in ('9', '0'):
                k += 2
        else:
            r.append(l[k])
            k += 1
    return r


def main():
    args, ram = sys.argv[1:], 2048
    if '--ram' in args:
        ram = int(args.pop(args.index('--ram') + 1))
        args.remove('--ram')
    tests = []                          # name, keys, files, what it leaves, reference

    def text(*p):
        return open(os.path.join(*p), newline='').read().replace('\r', '')
    for d in (os.path.join(CAD, 'samples'), os.path.join(CAD, 'sheets'), HERE):
        for n in sorted(os.listdir(d)):
            if n.endswith('.SCR'):
                sheet = d.endswith('sheets')
                tests.append((n[:-4], ['1', 'test', 'SCRIPT t'],
                              {'t.scr': text(d, n) + (SHEET if sheet else '') + END, 'tpl.txt': TPL}, 'result.dxf',
                              os.path.join(HERE if sheet else d, n[:-4] + '.DXF')))
    with tempfile.TemporaryDirectory(prefix='cadmt') as t:
        subprocess.run([sys.executable, os.path.join(HERE, 'mkdwg.py'), os.path.join(t, 'D')], check=True)
        dwg = open(os.path.join(t, 'D'), 'rb').read()
    tests.append(('DWG', ['2', 'd', 'SCRIPT t'], {'t.scr': END, 'd.dwg': dwg}, 'result.dxf', os.path.join(HERE, 'DWG.DXF')))
    tests.append(('PLOT', ['2', 'plate', 'SCRIPT t'],
                  {'t.scr': 'PLOT L Y Y M 5,5 A4 N 0.3 8 1=0.1 result\nQUIT\nY\n0\n'}, 'result.plt', os.path.join(HERE, 'PLATE.PLT')))
    no = [x[1:] for x in args if x[0] == '-']       # -NAME: all but that one
    args = [x for x in args if x[0] != '-']
    tests = [x for x in tests if x[0] not in no and (not args or x[0] in args)]

    bad = 0
    with tempfile.TemporaryDirectory(prefix='cadmt') as t:
        img = bytearray(open(WIN, 'rb').read())
        nz, at = usr_at(img)
        fs, usr = Fs(img, at), os.path.join(t, 'usr')
        fs.tree(1, usr)
        shutil.copytree(os.path.join(OUT, 'usr'), usr, dirs_exist_ok=True)
        os.makedirs(os.path.join(usr, 't'))
        for name, _, files, _, _ in tests:
            d = os.path.join(usr, 't', name)
            os.makedirs(d)
            for n, data in files.items():
                with open(os.path.join(d, n), 'wb') as f:
                    f.write(data if isinstance(data, bytes) else data.encode())
        with open(os.path.join(usr, 't', 'rc'), 'w') as f:
            f.write('window 0 0 512 256\nshell /bin/sh\ndone\n')
        with open(os.path.join(usr, 't', 'go'), 'w') as f:
            f.write(''.join('cd /usr/t/%s\ncad\necho >done\nsync\n' % x[0] for x in tests))
        sub = os.path.join(t, 'fs')
        subprocess.run([sys.executable, os.path.join(MINIX, 'ql', 'tools', 'mkminixfs.py'), sub, str(nz),
                        str(struct.unpack_from('>H', img, at + 1024)[0]), usr,
                        os.path.join(MINIX, 'ql', 'usrperms.txt')], check=True, stdout=subprocess.DEVNULL)
        data = open(sub, 'rb').read()
        img[at:at + len(data)] = data
        win, ini = os.path.join(t, 'minix.win'), os.path.join(t, 't.ini')
        with open(win, 'wb') as f:
            f.write(img)
        with open(ini, 'w') as f:
            f.write(INI % (SQLUX, ram, win))
        p = subprocess.Popen([sys.executable, os.path.join(SQLUX, 'tools', 'sqlux-run.py'), '--cwd', t, '-f', ini,
                              '--log', os.path.join(t, 'log'), '--stdin'], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                             stderr=subprocess.STDOUT, text=True)

        def step(s):
            p.stdin.write(s + '\n')
            p.stdin.flush()
            r = p.stdout.readline().strip()
            if r != 'ok':
                raise SystemExit('sqlux-run: %s: %s' % (s, r))

        def typ(s, gap=1):
            step('type:' + s)
            step('key:enter:0.1:%g' % gap)

        def left(name):
            f = Fs(open(win, 'rb').read(), at)
            return {n: f.read(i) for n, i in f.ls(f.ls(f.ls(1)['t'])[name]).items()}
        step('wait:10')
        typ('root', 2)
        typ('exec mgrstart -s /usr/t/rc', 9)
        typ('sh /usr/t/go', 4)
        for name, keys, _, get, ref in tests:
            start = time.time()
            for k in keys:
                typ(k, 2)
            r = {}
            while 'done' not in r and time.time() - start < 3000:
                step('wait:2')
                r = left(name)
            got = lines(r.get(get, b''))
            want = lines(open(ref, 'rb').read())
            ok = len(got) > 10 and noview(got) == noview(want)
            bad += not ok
            print('%-10s %s (%d s)' % (name, 'ok' if ok else 'FAILED', time.time() - start), flush=True)
            if not ok and os.environ.get('KEEP'):
                with open(os.path.join(os.environ['KEEP'], name + '.out'), 'w') as f:
                    f.write('\n'.join(got))
            if 'done' not in r:
                print('no end: the rest cannot be done')
                break
            step('wait:2')
        if os.environ.get('SHOT'):
            step('shot:' + os.environ['SHOT'])
        p.stdin.close()
        p.wait()
    sys.exit(1 if bad else 0)


if __name__ == '__main__':
    main()

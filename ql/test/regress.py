#!/usr/bin/env python3
"""regress.py [-r RAMTOP] [-t SECONDS] [-k DIR] [NAME...]: regression run of the Minix commands.

Boots build/minix.win in a private sQLux, mounts a scratch file system on /mnt (/dev/fm3) with
test data and one script, runs the tests of regress_tests.py (or those named) and compares what
each one wrote (stdout + stderr + exit status) with what is expected.  At the end the scratch
file system is checked with fsck, and every program of /bin and /usr/bin is read again and
compared with the PC's: without MMU a bad program can damage memory that is not its own.
-k DIR keeps the work directory there; -t: give up after so long without anything new on the
screen.  Exit status 0 if everything is right.
"""
import os, re, shutil, struct, subprocess, sys, tempfile, time
HERE = os.path.dirname(os.path.abspath(__file__))
QL = os.path.dirname(HERE)
sys.path[:0] = [QL + '/tools', HERE]
from qtest import Q
from screentext import decode
from regress_tests import T, BSDSUM, OD, data

BS = 1024


class MinixFS:
    """Read a V1, big-endian Minix file system."""
    def __init__(s, path):
        s.d = open(path, 'rb').read()
        s.nin, s.nz, s.im, s.zm = struct.unpack('>4H', s.d[1024:1032])
        s.itab = (2 + s.im + s.zm) * BS

    def data(s, n):
        o = s.itab + (n - 1) * 32
        size = struct.unpack('>L', s.d[o + 4:o + 8])[0]
        z = struct.unpack('>9H', s.d[o + 14:o + 32])
        blk = lambda b: s.d[b * BS:b * BS + BS] if b else bytes(BS)
        zs = list(z[:7])
        if size > 7 * BS:
            zs += struct.unpack('>512H', blk(z[7]))
        if size > (7 + 512) * BS:
            for i in struct.unpack('>512H', blk(z[8])):
                zs += struct.unpack('>512H', blk(i))
        return b''.join(blk(b) for b in zs[:(size + BS - 1) // BS])[:size]

    def ls(s, n=1):
        d = s.data(n)
        return {d[i + 2:i + 16].split(b'\0')[0].decode('latin-1'): struct.unpack('>H', d[i:i + 2])[0]
                for i in range(0, len(d), 16) if d[i:i + 2] != b'\0\0'}

    def path(s, p):
        n = 1
        for c in p.strip('/').split('/'):
            n = s.ls(n)[c]
        return n


def bsdsum(b):
    c = 0
    for x in b:
        c = ((c >> 1) + ((c & 1) << 15) + x) & 0xffff
    return c


def judge(test, out, D, env):
    """-> (passed, exit status, output, wanted)"""
    name, cmd, exp, opt = test
    m = re.search(r'rc=(-?\d+)\n$', out)
    rc = int(m[1]) if m else None
    if m:
        out = out[:m.start()]
    if exp is None or exp.startswith('$'):
        p = subprocess.run(['bash', '-c', cmd if exp is None else exp[1:]], cwd=D + '/pc/w', env=env,
                           stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        want, wrc = p.stdout.decode('latin-1'), p.returncode
    else:
        want, wrc = exp[1:], 1 if '1' in opt else 0
    x, y = out, want
    if 'w' in opt:
        x, y = [[' '.join(l.split()) for l in z.splitlines()] for z in (x, y)]
    if 'U' in opt:
        x, y = sorted(x.split()), sorted(y.split())
    if 'S' in opt:
        x, y = [[l.split()[:2] for l in z.splitlines()] for z in (x, y)]
    ok = bool(re.search(want, out, re.M)) if exp and exp[0] == '~' else x == y
    if 'r' in opt and rc != wrc:
        ok = False
    if rc is None or re.search(r'core dump|sig=|[Bb]us error|panic', out):
        ok = False
    return ok, rc, out, want


def main():
    av = sys.argv[1:]
    ramtop, limit, keep, names = 4096, 300, None, []
    while av:
        x = av.pop(0)
        if x == '-r': ramtop = int(av.pop(0))
        elif x == '-t': limit = int(av.pop(0))
        elif x == '-k': keep = av.pop(0)
        elif x in ('-h', '--help'): sys.exit(__doc__)
        else: names.append(x)
    tests = [x for x in T if not names or x[0] in names]
    D = os.path.abspath(keep) if keep else tempfile.mkdtemp(prefix='regress')
    for n in ('fs', 'pc', 'flp'):
        if os.path.isdir(D + '/' + n):
            shutil.rmtree(D + '/' + n)
    for n in ('fs/w', 'fs/o', 'fs/m4', 'pc/w', 'flp'):
        os.makedirs(D + '/' + n)
    data(D + '/fs/w')
    data(D + '/pc/w')
    open(D + '/pc/bsdsum.py', 'w').write(BSDSUM)
    open(D + '/pc/od.py', 'w').write(OD)
    s = 'PATH=/bin:/usr/bin; export PATH\n'
    for i, x in enumerate(tests):
        open(D + '/fs/o/t%d' % i, 'w').write('cd /mnt/w\n' + x[1] + '\n')
        s += 'echo %s\n>/mnt/o/%d\nsh /mnt/o/t%d >/mnt/o/%d 2>&1 </dev/null\necho "rc=$?" >>/mnt/o/%d\n' % (x[0], i, i, i, i)
    s += 'cd /\nsum /bin/* >/mnt/o/sums\nsum /usr/bin/* >>/mnt/o/sums\nsync\n'
    open(D + '/fs/run', 'w').write(s)
    subprocess.check_call([sys.executable, QL + '/tools/mkminixfs.py', D + '/flp/test_img', '4096', '1200',
                           D + '/fs'], stdout=subprocess.DEVNULL)
    open(D + '/flp/fs4_img', 'wb').write(bytes(102400))
    shutil.copy(QL + '/build/minix.win', D + '/minix.win')
    open(D + '/run.ini', 'w').write(
        'SYSROM = Minerva_1.98a1.bin\nROMDIR = %s\nRAMTOP = %d\nSPEED = 0\nSKIP_BOOT = 1\nFAST_STARTUP = 1\n'
        'BOOT_DEVICE = win1\nDEVICE = win1,minix.win,qdos-fs\nDEVICE = flp1,flp/,qdos-like\n'
        % (os.path.expanduser('~/src/sQLux-mcp/build/roms'), ramtop))
    q = Q(D, 'run.ini')

    def screen():
        return [l for l in decode(q.mem(0x20000, 0x8000)) if l and l != '?']

    def typ(s, wait=3):
        S = {'_': '-', '>': '.', '&': '7'}
        for c in s + '\n':
            if c in S: q.key(S[c], modifiers=['shift'])
            else: q.key({'\n': 'Return', ' ': 'space'}.get(c, c))
            time.sleep(.1)
        time.sleep(wait)
    try:
        t0 = time.time()
        while not any('login:' in l for l in screen()):
            if time.time() - t0 > 120:
                sys.exit('\n'.join(screen()) + '\nno login prompt')
            time.sleep(2)
        time.sleep(1)
        for c in ('root', 'fmap 3 flp1_test_img', 'fmap 4 flp1_fs4_img', 'mount /dev/fm3 /mnt', 'sh /mnt/run'):
            typ(c)
        last, tl = None, time.time()
        while True:
            time.sleep(4)
            c = screen()
            if len(c) > 1 and any(l.strip() in ('#', '# ?') for l in c[-2:]):
                break
            if c != last:
                last, tl = c, time.time()
            if time.time() - tl > limit:
                print('STUCK, nothing new in %d s:\n%s' % (limit, '\n'.join(c[-14:])))
                break
        typ('sync', 4)
        typ('umount /dev/fm3', 4)
        typ('fsck -a /dev/fm3', 40)
        end = screen()[-9:]
    finally:
        q.close()
    fs = MinixFS(D + '/flp/test_img')
    o = fs.ls(fs.path('o'))
    env = dict(os.environ, LC_ALL='C', HOME='/')
    bad = 0
    res = open(D + '/results', 'w')
    for i, x in enumerate(tests):
        if str(i) not in o:
            print('NOT RUN', x[0])
            bad += 1
            continue
        ok, rc, out, want = judge(x, fs.data(o[str(i)]).decode('latin-1'), D, env)
        bad += not ok
        if not ok:
            print('FAIL', x[0], 'rc=%s' % rc)
        res.write('%s %s: %s\nrc=%s\n--- got\n%s--- wanted\n%s\n' % ('ok' if ok else 'FAIL', x[0], x[1], rc, out[:3000], want[:3000]))
    if 'sums' in o:
        n = 0
        for l in fs.data(o['sums']).decode('latin-1').splitlines():
            w = l.split()
            f = QL + '/build/bin/' + os.path.basename(w[-1])
            if len(w) < 3 or not os.path.isfile(f):
                continue
            n += 1
            if bsdsum(open(f, 'rb').read()) != int(w[0]):
                print('FAIL', w[-1], 'is not the same as on the PC')
                bad += 1
        print('%d programs read again and compared' % n)
    print('\n'.join(end))
    print('%d tests, %d bad; details in %s/results' % (len(tests), bad, D))
    sys.exit(bad != 0)


main()

#!/usr/bin/env python3
"""peek.py WAIT sym[:len] ... : boot minix.ini, read kernel symbols (image base from the loader: 0x30300)."""
import sys, time, subprocess
sys.path.insert(0, '/home/alvaro/src/QL_MINIX/ql/tools')
from qtest import Q
syms = {}
for l in subprocess.check_output(['m68k-linux-gnu-nm', '/home/alvaro/src/QL_MINIX/ql/build/kernel0.elf']).decode().split('\n'):
    p = l.split()
    if len(p) == 3: syms[p[2]] = int(p[0], 16)
q = Q('/home/alvaro/src/QL_MINIX/ql', 'minix.ini')
time.sleep(float(sys.argv[1]))
B = 0x30300
for a in sys.argv[2:]:
    n, _, ln = a.partition(':')
    print(n, q.mem(B + syms[n], int(ln or 4)).hex())
q.close()

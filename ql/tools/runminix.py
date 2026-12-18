#!/usr/bin/env python3
import sys, time
sys.path.insert(0, '/home/alvaro/src/QL_MINIX/ql/tools')
from qtest import Q
ini = sys.argv[1] if len(sys.argv) > 1 else 'minix.ini'
shot = sys.argv[2] if len(sys.argv) > 2 else '/tmp/minix.png'
q = Q('/home/alvaro/src/QL_MINIX/ql', ini)
time.sleep(float(sys.argv[3]) if len(sys.argv) > 3 else 10)
q.shot(shot)
for _ in range(3):
    m = q.mem(0x20400, 16)
    print([int.from_bytes(m[i:i+4], 'big') for i in range(0, 16, 4)])
    time.sleep(2)
q.close()

#!/usr/bin/env python3
"""watch.py INI T0 T1 STEP : print decoded console text whenever it changes."""
import sys, time
sys.path.insert(0, '/home/alvaro/src/QL_MINIX/ql/tools')
from qtest import Q
from screentext import decode
q = Q('/home/alvaro/src/QL_MINIX/ql', sys.argv[1])
t0 = time.time()
t0w, t1w, step = float(sys.argv[2]), float(sys.argv[3]), float(sys.argv[4])
last = None
while time.time() - t0 < t1w:
    time.sleep(step)
    if time.time() - t0 < t0w: continue
    rows = [l for l in decode(q.mem(0x20000, 0x8000)) if l]
    if rows != last:
        print('--- t=%.1f' % (time.time() - t0))
        print('\n'.join(rows)); last = rows
q.close()

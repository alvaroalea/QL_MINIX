#!/usr/bin/env python3
"""shots.py INI OUTPREFIX T1 T2 ...  : boot, screenshot at the given seconds."""
import sys, time
sys.path.insert(0, '/home/alvaro/src/QL_MINIX/ql/tools')
from qtest import Q
q = Q('/home/alvaro/src/QL_MINIX/ql', sys.argv[1])
t0 = time.time()
for i, t in enumerate(sys.argv[3:]):
    time.sleep(max(0, float(t) - (time.time() - t0)))
    q.shot("%s%d.png" % (sys.argv[2], i))
q.close()

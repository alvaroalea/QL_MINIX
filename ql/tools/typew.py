#!/usr/bin/env python3
"""typew.py INI WAIT 'text' [secs]: boot, wait, type text, then print console changes (rows<25)."""
import sys,time
sys.path.insert(0,'/home/alvaro/src/QL_MINIX/ql/tools')
from qtest import Q
from screentext import decode
q=Q('/home/alvaro/src/QL_MINIX/ql',sys.argv[1])
time.sleep(float(sys.argv[2]))
txt=sys.argv[3].encode().decode('unicode_escape')
secs=float(sys.argv[4]) if len(sys.argv)>4 else 8
last=None
def show(tag):
    global last
    rows=[(i,l) for i,l in enumerate(decode(q.mem(0x20000,0x8000))) if l and i<25]
    if rows!=last:
        print('--- '+tag)
        for r,l in rows: print('%2d|%s'%(r,l))
        last=rows
for ch in txt:
    q.call('press_key', key='Return' if ch=='\n' else ('space' if ch==' ' else ch), hold_ms=80)
    time.sleep(0.25)
t0=time.time()
while time.time()-t0<secs:
    time.sleep(0.3); show('t+%.1f'%(time.time()-t0))
q.close()

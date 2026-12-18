#!/usr/bin/env python3
"""type.py INI WAIT 'text\\n' ... : boot, wait, type each string (\\n = Enter), dump console."""
import sys, time
sys.path.insert(0, '/home/alvaro/src/QL_MINIX/ql/tools')
from qtest import Q
from screentext import decode
# US keymap: characters that need Shift
KEYS = {'_': ('-', ['shift']), '>': ('.', ['shift']), '<': (',', ['shift']),
        '|': ('\\', ['shift']), '"': ("'", ['shift']), '*': ('8', ['shift']),
        '?': ('/', ['shift']), ':': (';', ['shift']), '$': ('4', ['shift'])}
KEYS.update({c: (c.lower(), ['shift']) for c in 'ABCDEFGHIJKLMNOPQRSTUVWXYZ'})
q = Q('/home/alvaro/src/QL_MINIX/ql', sys.argv[1])
time.sleep(float(sys.argv[2]))
def dump(tag):
    print('--- ' + tag)
    print('\n'.join('%2d|%s'%(i,l) for i,l in enumerate(decode(q.mem(0x20000, 0x8000))) if l))
dump('boot')

for s in sys.argv[3:]:
    s = s.encode().decode('unicode_escape')
    for ch in s:
        k, mods = KEYS.get(ch, (ch, []))
        q.key('Return' if ch == '\n' else ('space' if ch == ' ' else k), **({'modifiers': mods} if mods else {}))
        time.sleep(0.15)
    time.sleep(2.0)
    dump(repr(s))
q.close()

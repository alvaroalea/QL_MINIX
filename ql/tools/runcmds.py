#!/usr/bin/env python3
"""runcmds.py INI BOOTWAIT 'SECS:command' ... : boot, log in as root, run each command
(typed one key at a time), wait SECS after each one and print the last rows of the console.
Commands are literal text (no \\n escapes); Enter is sent after each one.

Serial tests: with SERPTY=1 in the environment, QDOS ser1 (Minix /dev/tty1) is connected to a
host pty pair (socat); the host end is $SER.  The pseudo command '0:@host' starts the shell
command in $HOSTCMD on the host (stdout/stderr -> $T/host.log, printed at the end)."""
import os, subprocess, sys, tempfile, time
sys.path.insert(0, '/home/alvaro/src/QL_MINIX/ql/tools')
from qtest import Q
from screentext import decode
KEYS = {'_': ('-', ['shift']), '>': ('.', ['shift']), '<': (',', ['shift']),
        '|': ('\\', ['shift']), '"': ("'", ['shift']), '*': ('8', ['shift']),
        '?': ('/', ['shift']), ':': (';', ['shift']), '$': ('4', ['shift']),
        '(': ('9', ['shift']), ')': ('0', ['shift']), '&': ('7', ['shift']),
        '!': ('1', ['shift']), '#': ('3', ['shift']), '%': ('5', ['shift']),
        '+': ('=', ['shift']), '{': ('[', ['shift']), '}': (']', ['shift'])}
KEYS.update({c: (c.lower(), ['shift']) for c in 'ABCDEFGHIJKLMNOPQRSTUVWXYZ'})
ini = sys.argv[1]
T = tempfile.mkdtemp(prefix='sertest')
sock = None
if os.environ.get('SERPTY'):
    sock = subprocess.Popen(['socat', 'PTY,raw,echo=0,link=%s/ql' % T, 'PTY,raw,echo=0,link=%s/host' % T],
                            stderr=subprocess.DEVNULL)
    while not (os.path.exists(T + '/ql') and os.path.exists(T + '/host')): time.sleep(0.1)
    ini = T + '/run.ini'
    open(ini, 'w').write(open('/home/alvaro/src/QL_MINIX/ql/' + sys.argv[1]).read() + '\nSER1 = %s/ql\n' % T)
q = Q('/home/alvaro/src/QL_MINIX/ql', ini)
hostp = None
time.sleep(float(sys.argv[2]))
def rows(n=int(__import__("os").environ.get("ROWS","14"))):
    r = [l for l in decode(q.mem(0x20000, 0x8000)) if l and l != '?']
    return r[-n:]
def typeline(s):
    for ch in s + '\n':
        k, mods = KEYS.get(ch, (ch, []))
        q.key('Return' if ch == '\n' else ('space' if ch == ' ' else ('Tab' if ch == '\t' else k)), **({'modifiers': mods} if mods else {}))
        time.sleep(0.12)
typeline('root'); time.sleep(3)
for a in sys.argv[3:]:
    secs, cmd = a.split(':', 1)
    if cmd == '@host':
        hostp = subprocess.Popen(['bash', '-c', os.environ['HOSTCMD']], cwd=T, stdout=open(T + '/host.log', 'w'),
                                 stderr=subprocess.STDOUT, env=dict(os.environ, SER=T + '/host', T=T))
        time.sleep(float(secs)); continue
    if cmd == '@wait':
        time.sleep(float(secs)); print('=== wait'); print('\n'.join(rows())); continue
    typeline(cmd); time.sleep(float(secs))
    print('=== ' + cmd); print('\n'.join(rows()))
if hostp:
    print('=== host log'); print(open(T + '/host.log', errors='replace').read()[-1500:])
    hostp.terminate()
q.close()
if sock: sock.terminate()

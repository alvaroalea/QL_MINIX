#!/usr/bin/env python3
"""mkman.py DESTDIR: build the man archive DESTDIR/man1 from ql/doc/man/*.txt (written by hand)
and ql/doc/man/auto/*.txt (made by genman.py).

Format read by man(1) (src/commands/man.c): the pages are concatenated, each one starts
with a line "#name1, name2 ..." and its text follows until the next line starting with '#'.
The index (._man1) is made here too: man(1) makes it when it is older than man1, but it needs to read the
whole file (and mkminixfs.py gives ._man* a later time for that reason)."""
import glob, os, struct, sys
dest = sys.argv[1]
here = os.path.dirname(os.path.abspath(__file__))
os.makedirs(dest, exist_ok=True)
out = bytearray()
index = []
NAME_SIZE = 12	# struct INDEX of man.c: long page_pos; char page_name[NAME_SIZE]
WIDTH = 63	# the console has 64 columns and does not wrap


def wrap(l):
    r = []
    ind = len(l) - len(l.lstrip()) + 4
    while len(l) > WIDTH:
        c = max(l.rfind(' ', ind, WIDTH + 1), l.rfind('|', ind, WIDTH))
        if c < 0: break
        r.append(l[:c].rstrip()); l = ' ' * ind + l[c:].lstrip()
    return r + [l]


pages = [f for d in ('*.txt', 'auto/*.txt') for f in glob.glob(os.path.join(here, 'doc', 'man', d))]
for f in sorted(pages, key=os.path.basename):
    t = open(f).read().rstrip('\n') + '\n'
    assert not any(l.startswith('#') for l in t.split('\n')[1:]), f
    head, body = t.split('\n', 1)
    t = head + '\n' + '\n'.join(x for l in body.split('\n') for x in wrap(l))
    index += [(n.strip().encode()[:NAME_SIZE], len(out) + 1) for n in t.split('\n')[0].replace(' ', ',').split(',') if n.strip()]
    out += b'#' + t.encode('ascii', 'replace')
open(os.path.join(dest, 'man1'), 'wb').write(out)
open(os.path.join(dest, '._man1'), 'wb').write(b''.join(struct.pack('>L12s', pos, n) for n, pos in sorted(index)))
names = [n for n, _ in index]
for n in sorted(set(n for n in names if names.count(n) > 1)): print('mkman: %s is in two pages' % n.decode(), file=sys.stderr)
print('mkman: %d pages, %d bytes' % (len(pages), len(out)), file=sys.stderr)

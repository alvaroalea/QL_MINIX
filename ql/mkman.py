#!/usr/bin/env python3
"""mkman.py DESTDIR: build the man archive DESTDIR/man1 from ql/doc/man/*.txt.

Format read by man(1) (src/commands/man.c): the pages are concatenated, each one starts
with a line "#name1, name2 ..." and its text follows until the next line starting with '#'.
The index (._man1) is rebuilt by man on its first run."""
import glob, os, sys
dest = sys.argv[1]
here = os.path.dirname(os.path.abspath(__file__))
os.makedirs(dest, exist_ok=True)
out = bytearray()
for f in sorted(glob.glob(os.path.join(here, 'doc', 'man', '*.txt'))):
    t = open(f).read().rstrip('\n') + '\n'
    assert not any(l.startswith('#') for l in t.split('\n')[1:]), f
    out += b'#' + t.encode('ascii', 'replace')
open(os.path.join(dest, 'man1'), 'wb').write(out)
print('mkman: %d pages, %d bytes' % (len(glob.glob(os.path.join(here, 'doc', 'man', '*.txt'))), len(out)), file=sys.stderr)

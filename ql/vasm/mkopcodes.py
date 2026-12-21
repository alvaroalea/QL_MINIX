#!/usr/bin/env python3
"""Keep only the mnemonics a plain 68000 can execute from vasm's opcodes.h.

usage: mkopcodes.py [-68020] opcodes.h > cpus/m68k/opcodes.h
(an entry is kept when its availability mask names m68000 or m68000up; with
-68020 also the 68010/68020/68030/CPU32 ones (about 130 entries); the
original order is kept because vasm relies on it).  Needed because with
gcc -mshort the full table (2800 entries) exceeds the 32 KB object limit."""
import re, sys
args = sys.argv[1:]
keep = {"m68000", "m68000up"}
if args[0] == "-68020":
    keep |= {"m68010up", "m68020up", "m68030", "m68030up", "cpu32"}
    args.pop(0)
n = k = 0
for l in open(args[0]):
    if l.startswith('  "'):
        n += 1
        m = re.search(r',\s*([A-Za-z0-9_|& ~()]+)\}\s*,?\s*(/\*.*\*/)?\s*$', l.rstrip())
        toks = set(x.strip() for x in m.group(1).split("|")) if m else set()
        if not toks & keep:
            continue
        k += 1
    sys.stdout.write(l)
sys.stderr.write("kept %d of %d mnemonics\n" % (k, n))

#!/usr/bin/env python3
"""mkpsdb.py OUT : make /etc/psdatabase for ps from the ELF files left by mkimage.py (build/{kernel,mm,fs}0.elf).
ps reads the kernel proc/tasktab through /dev/kmem (offset = link address, /dev/kmem starts at the kernel
its text; see memory.c) and mproc/fproc through /dev/mem relative to the start of the mm/fs data (also just after their text):
mm/fs: value = symbol - ql_etext of that component."""
import struct, subprocess, sys
B = '/home/alvaro/src/QL_MINIX/ql/build/'
def syms(elf):
    d = {}
    for l in subprocess.check_output(['m68k-linux-gnu-nm', elf]).decode().split('\n'):
        p = l.split()
        if len(p) == 3: d[p[2]] = int(p[0], 16)
    return d
def text_start(elf):
    for l in subprocess.check_output(['m68k-linux-gnu-readelf', '-S', '-W', elf]).decode().split('\n'):
        if ' .text ' in l:
            return int(l.split('.text')[1].split()[1], 16)
def nl(name, val):	# struct nlist: char n_name[8]; long n_value; uchar sclass, numaux; ushort type
    return struct.pack('>8sLBBH', name.encode(), val, 0, 0, 0)
k, m, f = (syms(B + x + '0.elf') for x in ('kernel', 'mm', 'fs'))
out = b''
out += nl('_proc', k['proc']) + nl('', 0)
out += nl('_tasktab', k['tasktab']) + nl('', 0)
out += nl('_mproc', m['mproc'] - m['ql_etext']) + nl('', 0)
out += nl('_fproc', f['fproc'] - f['ql_etext']) + nl('', 0)
open(sys.argv[1], 'wb').write(out)
print('psdatabase', len(out), 'bytes')

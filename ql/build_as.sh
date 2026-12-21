#!/bin/bash
# Cross-compile the trimmed vasm (ql/vasm) as the Minix/QL command `as`.
# usage: build_as.sh        -> build/bin/as and a size report
cd "$(dirname "$0")"
S=../src
L=build/lib
V=vasm
mkdir -p build/bin build/as
LG=$(m68k-linux-gnu-gcc -m68000 -mshort -print-libgcc-file-name)
CF="-std=gnu89 -U__STDC__ -D_POSIX_SOURCE -D_MINIX -DUNIX -DOUTMINIX -DSRCREADINC=0x2000 -DSYMHTABSIZE=0x400 -DMNEMOHTABSIZE=0x200 -DMACROHTABSIZE=0x40 -DSTRUCTHTABSIZE=0x40 -m68000 -mshort -ffreestanding -fno-pic -fno-ivopts -fno-tree-slsr -fno-tree-scev-cprop -fno-store-merging -fno-expensive-optimizations -fno-tree-ch -fno-tree-forwprop -mstrict-align ${ASOPT:--Os} -w -DSEEK_SET=0 -DSEEK_CUR=1 -DSEEK_END=2 -include sys/types.h -I$V/minix_compat -I$S/include -I$V -I$V/cpus/m68k -I$V/syntax/std"
OBJS=
for f in vasm atom expr symtab symbol error parse reloc hugeint cond listing source supp dwarf osdep output_minix cpus/m68k/cpu syntax/std/syntax minix_compat/stubs; do
	o=build/as/$(basename $f).o
	m68k-linux-gnu-gcc $CF -c $V/$f.c -o $o 2>build/as/$(basename $f).err || { echo "CC FAIL $f"; head -5 build/as/$(basename $f).err; continue; }
	OBJS="$OBJS $o"
done
python3 tools/mkexe.py build/bin/as -s ${ASSTACK:-400000} $L/crtso.o $OBJS $L/libc.a $LG 2>build/as/link.err || { echo "LINK FAIL"; grep -c undefined build/as/link.err; grep "undefined reference" build/as/link.err | sed 's/.*undefined/undefined/' | sort | uniq -c | sort -rn | head -20; exit 1; }
m68k-linux-gnu-size $OBJS | tail -n +1
ls -l build/bin/as

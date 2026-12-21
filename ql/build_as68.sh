#!/bin/bash
# Cross-compile as68 (xtc68/as68, Sozobon jas) for Minix/QL -> build/bin/as68
cd "$(dirname "$0")"
S=../src
L=build/lib
V=xtc68/as68
mkdir -p build/bin build/as68
LG=$(m68k-linux-gnu-gcc -m68000 -mshort -print-libgcc-file-name)
CF="-std=gnu89 -U__STDC__ -D_POSIX_SOURCE -D_MINIX -DMINIX -DMINIXOBJ -DLABELDIFF -m68000 -mshort -ffreestanding -fno-pic -fno-ivopts -fno-tree-slsr -fno-tree-scev-cprop -fno-store-merging -fno-expensive-optimizations -fno-tree-ch -fno-tree-forwprop -mstrict-align ${ASOPT:--Os} -w -include sys/types.h -I$V/minix_compat -I$S/include -I$V"
OBJS=
for f in cbuf gen lex main ops opt parse pass scan sym cross minixobj; do
	o=build/as68/$f.o
	m68k-linux-gnu-gcc $CF -c $V/$f.c -o $o 2>build/as68/$f.err || { echo "CC FAIL $f"; head -5 build/as68/$f.err; continue; }
	OBJS="$OBJS $o"
done
python3 tools/mkexe.py build/bin/as68 -s ${ASSTACK:-120000} $L/crtso.o $OBJS $L/libc.a $LG 2>build/as68/link.err || { echo "LINK FAIL"; grep "undefined reference" build/as68/link.err | sed 's/.*undefined/undefined/' | sort | uniq -c | sort -rn | head -20; exit 1; }
m68k-linux-gnu-size $OBJS | tail -n +1
ls -l build/bin/as68

#!/bin/bash
# Cross-compile cpp (xtc68/c68, GNU cccp 1.39) for Minix/QL -> build/bin/c68
cd "$(dirname "$0")"
S=../src
L=build/lib
V=xtc68/c68
mkdir -p build/bin build/c68
LG=$(m68k-linux-gnu-gcc -m68000 -mshort -print-libgcc-file-name)
CF="-std=gnu89 -D_POSIX_SOURCE -D_MINIX -DMINIX -DXTC68 -DMINIX -DNDEBUG $C68X -m68000 -mshort -ffreestanding -nostdinc -fno-pic -fno-ivopts -fno-tree-slsr -fno-tree-scev-cprop -fno-store-merging -fno-expensive-optimizations -fno-tree-ch -fno-tree-forwprop -mstrict-align ${ASOPT:--O1} -w -include sys/types.h -I$V/minix_compat -I$S/include -I$V"
OBJS=
for f in analyze cglbdef cmain decl expr extern genstmt genutil getsym init intexpr list memmgt msgout optimize outgen stmt symbol system types gen68k genffp genieee peep68k out68k_a out68k_q reg68k minix_compat/stubs; do
	o=build/c68/$(basename $f).o
	m68k-linux-gnu-gcc $CF -c $V/$f.c -o $o 2>build/c68/$(basename $f).err || { echo "CC FAIL $f"; head -8 build/c68/$(basename $f).err; continue; }
	OBJS="$OBJS $o"
done
# soft-float for the compiler's own constant arithmetic (libgcc's is 68020/FPU code)
m68k-linux-gnu-gcc $CF -c rt/softdf.c -o build/c68/softdf.o || exit 1
# strtod for the literals (getsym.c exact_rval), gcc flavoured like softdf.o (calls __muldf3 etc.)
m68k-linux-gnu-gcc $CF -O2 -c lib/strtod.c -o build/c68/strtod.o || exit 1
OBJS="$OBJS build/c68/softdf.o build/c68/strtod.o"
python3 tools/mkexe.py build/bin/c68 -s ${C68STACK:-90000} $L/crtso.o $OBJS $L/libc.a $LG 2>build/c68/link.err || { echo "LINK FAIL"; grep "undefined reference" build/c68/link.err | sed 's/.*undefined/undefined/' | sort | uniq -c | sort -rn | head -30; exit 1; }
m68k-linux-gnu-size $OBJS | tail -n +1
ls -l build/bin/c68

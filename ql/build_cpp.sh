#!/bin/bash
# Cross-compile cpp (xtc68/cpp, GNU cccp 1.39) for Minix/QL -> build/bin/cpp
cd "$(dirname "$0")"
S=../src
L=build/lib
V=xtc68/cpp
mkdir -p build/bin build/cpp
LG=$(m68k-linux-gnu-gcc -m68000 -mshort -print-libgcc-file-name)
CF="-std=gnu89 -D_POSIX_SOURCE -D_MINIX -DMINIX -DCPLUSPLUS $CPPX -DGCC_INCLUDE_DIR=\"/usr/include\" -DGPLUSPLUS_INCLUDE_DIR=\"/usr/include\" -m68000 -mshort -ffreestanding -nostdinc -fno-pic -fno-ivopts -fno-tree-slsr -fno-tree-scev-cprop -fno-store-merging -fno-expensive-optimizations -fno-tree-ch -fno-tree-forwprop -mstrict-align ${ASOPT:--O1} -w -include sys/types.h -I$V/minix_compat -I$S/include -I$V"
OBJS=
for f in cccp cexp version minix_compat/stubs; do
	o=build/cpp/$(basename $f).o
	m68k-linux-gnu-gcc $CF -c $V/$f.c -o $o 2>build/cpp/$(basename $f).err || { echo "CC FAIL $f"; head -8 build/cpp/$(basename $f).err; continue; }
	OBJS="$OBJS $o"
done
python3 tools/mkexe.py build/bin/cpp -s ${CPPSTACK:-60000} $L/crtso.o $OBJS $L/libc.a $LG 2>build/cpp/link.err || { echo "LINK FAIL"; grep "undefined reference" build/cpp/link.err | sed 's/.*undefined/undefined/' | sort | uniq -c | sort -rn | head -30; exit 1; }
m68k-linux-gnu-size $OBJS | tail -n +1
ls -l build/bin/cpp

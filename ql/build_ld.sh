#!/bin/bash
# Build ld (ql/ld/ld.c) for Minix/QL into build/bin/ld
cd "$(dirname "$0")"
S=../src
L=build/lib
mkdir -p build/bin build/cmd
LG=$(m68k-linux-gnu-gcc -m68000 -mshort -print-libgcc-file-name)
CF="-std=gnu89 -U__STDC__ -D_POSIX_SOURCE -D_MINIX -m68000 -mshort -ffreestanding -fno-pic -fno-ivopts -fno-tree-slsr -fno-tree-scev-cprop -fno-store-merging -fno-expensive-optimizations -fno-tree-ch -mstrict-align -Os -w -I$S/include"
m68k-linux-gnu-gcc $CF -c ld/ld.c -o build/cmd/ld.o || exit 1
python3 tools/mkexe.py build/bin/ld -s ${LDSTACK:-60000} $L/crtso.o build/cmd/ld.o $L/libc.a $LG || exit 1
ls -l build/bin/ld

#!/bin/bash
# Build the cc driver (ql/devel/cc.c, replaces the old sh script) for Minix/QL into build/bin/cc
cd "$(dirname "$0")"
S=../src
L=build/lib
mkdir -p build/bin build/cmd
LG=$(m68k-linux-gnu-gcc -m68000 -mshort -print-libgcc-file-name)
CF="-std=gnu89 -U__STDC__ -D_POSIX_SOURCE -D_MINIX -m68000 -mshort -ffreestanding -fno-pic -fno-ivopts -fno-tree-slsr -fno-tree-scev-cprop -fno-store-merging -fno-expensive-optimizations -fno-tree-ch -mstrict-align -Os -w -I$S/include"
m68k-linux-gnu-gcc $CF -c devel/cc.c -o build/cmd/cc.o || exit 1
python3 tools/mkexe.py build/bin/cc -s ${CCDSTACK:-8000} $L/crtso.o build/cmd/cc.o $L/libc.a $LG || exit 1
ls -l build/bin/cc

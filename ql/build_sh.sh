#!/bin/bash
# Build the Bourne shell: build/bin/sh.   SHOPT=-O2 (default) / -O1 / -O0
set -e
cd "$(dirname "$0")"
S=../src
L=build/lib
mkdir -p build
LG=$(m68k-linux-gnu-gcc -m68000 -mshort -print-libgcc-file-name)
CF="-std=gnu89 -U__STDC__ -D_POSIX_SOURCE -D_MINIX -m68000 -mshort -ffreestanding -fno-pic -fno-ivopts -fno-tree-slsr -fno-tree-scev-cprop -fno-store-merging -fno-expensive-optimizations -fno-tree-ch -mstrict-align ${SHOPT:--O0} -w -I$S/include"
mkdir -p build/sh build/bin
for f in $S/commands/sh/sh*.c; do
  m68k-linux-gnu-gcc $CF -c $f -o build/sh/$(basename ${f%.c}).o
done
python3 tools/mkexe.py build/bin/sh -s 0x4000 $L/crtso.o build/sh/*.o $L/libc.a $LG

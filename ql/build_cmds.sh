#!/bin/bash
# Compile Minix commands (src/commands) for the QL into build/bin/<name>.
# usage: build_cmds.sh name...    (single-file commands: src/commands/NAME.c)
cd "$(dirname "$0")"
S=../src
L=build/lib
mkdir -p build
LG=$(m68k-linux-gnu-gcc -m68000 -mshort -print-libgcc-file-name)
CF="-std=gnu89 -U__STDC__ -D_POSIX_SOURCE -D_MINIX -m68000 -mshort -ffreestanding -fno-pic -fno-ivopts -fno-tree-slsr -fno-tree-scev-cprop -fno-store-merging -fno-expensive-optimizations -mstrict-align ${CMDOPT:--O2} -w -I$S/include"
mkdir -p build/bin build/cmd
for n in "$@"; do
	XO=; case $n in df|fmap) XO=-O0;; esac	# df.c getname() is miscompiled at -O2 (mtab line not split)
	m68k-linux-gnu-gcc $CF $XO -c $S/commands/$n.c -o build/cmd/$n.o 2>build/cmd/$n.err || { echo "CC FAIL $n"; head -3 build/cmd/$n.err; continue; }
	python3 tools/mkexe.py build/bin/$n $L/crtso.o build/cmd/$n.o $L/libc.a $LG 2>build/cmd/$n.lerr || { echo "LINK FAIL $n"; tail -3 build/cmd/$n.lerr; continue; }
	echo "ok $n"
done

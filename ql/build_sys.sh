#!/bin/bash
# Compile mm, fs and init (src/tools/init.c) with gcc.  Output: build/{mm,fs,init}/*.o
set -e
cd "$(dirname "$0")"
S=../src
CF="-std=gnu89 -U__STDC__ -D_POSIX_SOURCE -m68000 -mshort -ffreestanding -fno-pic -fno-ivopts -fno-tree-slsr -fno-tree-scev-cprop -fno-store-merging -fno-expensive-optimizations -fno-tree-ch -mstrict-align -O2 -w -I$S/include"
# what uname(2) answers (mm/getset.c): build date, and commit with a + if src/ or ql/ have changes
UTS=$(LC_ALL=C date +%d%b%y)
ID=$(git rev-parse --short=8 HEAD 2>/dev/null) || ID=unknown
[ $ID = unknown ] || git diff --quiet HEAD -- $S . 2>/dev/null || ID=$ID+
CF="$CF -DUTS_VERSION=\"$UTS\" -DUTS_ID=\"$ID\""
for c in mm fs; do
	mkdir -p build/$c
	for f in $S/$c/*.c; do
		m68k-linux-gnu-gcc $CF -I$S/$c -c $f -o build/$c/$(basename $f .c).o
	done
done
mkdir -p build/init
m68k-linux-gnu-gcc $CF -c $S/tools/init.c -o build/init/init.o

#!/bin/sh
# Build libc.a and the runtime objects with m68k-linux-gnu-gcc (16-bit int).
set -e
cd "$(dirname "$0")"
S=../src
B=build/lib
mkdir -p $B
CF="-std=gnu89 -U__STDC__ -D_POSIX_SOURCE -m68000 -mshort -ffreestanding -fno-pic -fno-ivopts -fno-tree-slsr -fno-tree-scev-cprop -fno-store-merging -fno-expensive-optimizations -fno-tree-ch -mstrict-align -w -I$S/include"
AS="m68k-linux-gnu-as --register-prefix-optional -m68000"
rm -f $B/*.o $B/libc.a
for f in $S/lib/ansi/*.c $S/lib/posix/*.c $S/lib/other/*.c; do
	o=$B/$(basename $f .c).o
	opt=-O2
	case $f in */regsub.c) opt=-O0;; esac
	m68k-linux-gnu-gcc $CF $opt -c $f -o $o
done
for f in rt/*.s; do $AS $f -o $B/$(basename $f .s).o; done
cd $B
# crtso/head/brksize are linked explicitly; the rest goes in the archive
rm -f libc.a
m68k-linux-gnu-ar rcs libc.a $(ls *.o | grep -v -E '^(head|crtso)\.o$')
echo "libc.a: $(ls *.o | wc -l) objects"

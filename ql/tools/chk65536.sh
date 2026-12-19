#!/bin/bash
# chk65536.sh FILE.c [gcc flags...]: compile with the Minix/QL flags (+ -g) and list the
# instructions that look like the GCC -mshort sizetype miscompile (p[-1] -> p + 65535,
# immediate 65530..65540 used as an address/offset) together with the source line.
F=$1; shift
S=$(dirname "$0")/../../src
T=$(mktemp -d)
m68k-linux-gnu-gcc -std=gnu89 -U__STDC__ -D_POSIX_SOURCE -D_MINIX -m68000 -mshort -ffreestanding -fno-pic -fno-ivopts -fno-tree-slsr -fno-tree-scev-cprop -fno-store-merging -fno-expensive-optimizations -fno-tree-ch -fno-tree-forwprop -mstrict-align -O2 -w -I$S/include -g "$@" -c $F -o $T/x.o || { rm -rf $T; exit 1; }
m68k-linux-gnu-objdump -dl --no-show-raw-insn $T/x.o | awk '
/^[^ ].*:[0-9]+( |$)/ { loc=$0 }
/^ *[0-9a-f]+:\t(moveal|lea|addl|subl|movel|addal|subal) .*#(655[3-4][0-9])/ { print loc " :: " $0 }' | grep -v 'andil\|cmpil' | sort -u
rm -rf $T

#!/bin/bash
# Compile Minix commands (src/commands) for the QL into build/bin/<name>.
# usage: build_cmds.sh name...    (single-file commands: src/commands/NAME.c)
cd "$(dirname "$0")"
S=../src
L=build/lib
mkdir -p build
LG=$(m68k-linux-gnu-gcc -m68000 -mshort -print-libgcc-file-name)
CF="-std=gnu89 -U__STDC__ -D_POSIX_SOURCE -D_MINIX -m68000 -mshort -ffreestanding -fno-pic -fno-ivopts -fno-tree-slsr -fno-tree-scev-cprop -fno-store-merging -fno-expensive-optimizations -fno-tree-ch -mstrict-align ${CMDOPT:--O2} -w -I$S/include"
mkdir -p build/bin build/cmd
for n in "$@"; do
	XO=; case $n in df|fmap|dd|more|readfs|date) XO=-O0;; ed) XO=-fno-tree-forwprop;; esac	# GCC14 -mshort folds p[-1] after ++ into +65536 (see doc/TODO.md)
	tools/mcc $CF $XO -c $S/commands/$n.c -o build/cmd/$n.o 2>build/cmd/$n.err || { echo "CC FAIL $n"; head -3 build/cmd/$n.err; continue; }
	# stack+heap room (what fixbin.sh did with chmem on the 8086); the default is 12 KB
	case $n in
	sort) ST=36864;; mref) ST=32768;;
	cgrep|last|man) ST=10000;; cp|nm|roff|strip|strings) ST=16000;; du|pr) ST=32000;;
	dd|mkfs|mkproto) ST=40000;; cdiff|diff) ST=28000;;
	compress) ST=64000;;
	cpdir|cron|ed|file|find|fix|fsck|ps|readfs|sed|tar|treecmp) ST=48000;;
	*) ST=;; esac
	[ -n "$ST" ] && ST="-s $ST"
	python3 tools/mkexe.py build/bin/$n $ST $L/crtso.o build/cmd/$n.o $L/libc.a $LG 2>build/cmd/$n.lerr || { echo "LINK FAIL $n"; tail -3 build/cmd/$n.lerr; continue; }
	echo "ok $n"
done

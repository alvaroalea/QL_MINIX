#!/bin/bash
# Compile a multi-file Minix command (src/commands/DIR/) for the QL into build/bin/NAME.
# usage: [ONLY=file] build_dir.sh DIR [-n NAME] [-s STACK] [-D...|-U...|-I...|-O<n>] ...   (ONLY=file builds one source file of DIR as NAME)
#   objects: every *.c of DIR unless the program is listed in DIRSRC below
# The per-program settings (source list, defines, stack+heap room) live in the table below.
cd "$(dirname "$0")"
S=../src
L=build/lib
D=$1; shift; SRCDIR=${SRCDIR:-$S/commands/$D}
NAME=$D; STACK=; EXTRA=; SRCS=; OPT=-O2
# program table: DIR) SRCS="..." EXTRA="defines" STACK=bytes
case $D in
make)   SRCS="check input macro main make reader rules"; EXTRA="-Dunix";;
ar)     SRCS="archiver rd_object wr_arhdr wr_object wr_ranlib"; EXTRA="-I$S/commands/ar -DAAL";;
m4)     SRCS="main eval serv look misc expr"; EXTRA="-DEXTENDED";;
patch)  SRCS="patch pch inp util version"; EXTRA="-DVOIDSIG -DCHARSPRINTF";;
nroff)  SRCS="main command text io macros strings escape low"; EXTRA="-D_MINIX";;
indent) SRCS="indent io lexi parse comment args";;
bawk)   SRCS="bawk bawkact bawkdo bawkpat bawksym";;
ic)     SRCS="ic ic_input ic_output";;
mined)  SRCS="mined1 mined2";;
kermit) SRCS="ckcmai ckucmd ckuusr ckuus2 ckuus3 ckcpro ckcfns ckcfn2 ckucon ckutio ckufio ckudia ckuscr"; EXTRA="-DV7 -DMINIX";;
zmodem) EXTRA="-DV7";;
de)     SRCS="de de_stdin de_stdout de_diskio de_recover"; EXTRA="-include $PWD/de_align.h";;
elvis)  SRCS="blk cmd1 cmd2 curses cut ex input main misc modify move1 move2 move3 move4 move5 opts recycle redraw regexp regsub system tio tmp vars vcmd vi"; EXTRA="-DCRUNCH -include sys/types.h";;
esac
# stack+heap room added to the program (what chmem =N did on the 8086), default 12 KB
case $D in
make) STACK="-s 0x6000";; ar) STACK="-s 0x8000";; m4) STACK="-s 0x8000";; patch) STACK="-s 0x8000";;
nroff) STACK="-s 0x8000";; indent) STACK="-s 0xC000";; bawk) STACK="-s 0x8000";; ic) STACK="-s 0x4000";;
mined) STACK="-s 0x8000";; elvis) STACK="-s 0xC000";; kermit) STACK="-s 0x8000";; zmodem) STACK="-s 0x6000";;
de) STACK="-s 0xA000";;
esac
while [ $# -gt 0 ]; do case $1 in
	-n) NAME=$2; shift;; -s) STACK="-s $2"; shift;; -O*) OPT=$1;; *) EXTRA="$EXTRA $1";; esac; shift; done
[ -n "$ONLY" ] && SRCS=$ONLY
[ -n "$SRCS" ] || SRCS=$(cd $SRCDIR && ls *.c | sed 's/\.c$//')
LG=$(m68k-linux-gnu-gcc -m68000 -mshort -print-libgcc-file-name)
CF="-std=gnu89 -U__STDC__ -D_POSIX_SOURCE -D_MINIX -m68000 -mshort -ffreestanding -fno-pic -fno-ivopts -fno-tree-slsr -fno-tree-scev-cprop -fno-store-merging -fno-expensive-optimizations -fno-tree-ch -fno-tree-forwprop -mstrict-align $OPT -w -I$S/include -I$SRCDIR $EXTRA"
O=build/cmd/$D; mkdir -p $O build/bin
OBJS=
for f in $SRCS; do
	m68k-linux-gnu-gcc $CF -c $SRCDIR/$f.c -o $O/$f.o 2>$O/$f.err || { echo "CC FAIL $D/$f"; head -5 $O/$f.err; exit 1; }
	OBJS="$OBJS $O/$f.o"
done
python3 tools/mkexe.py build/bin/$NAME $STACK $L/crtso.o $OBJS $L/libc.a $LG 2>$O/link.err || { echo "LINK FAIL $D"; grep -v '^$' $O/link.err | tail -8; exit 1; }
echo "ok $NAME ($(stat -c %s build/bin/$NAME) bytes)"

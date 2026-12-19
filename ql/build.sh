#!/bin/bash
# Build the Minix/QL kernel image (work in progress: mm/fs/init are dummies).
set -e
cd "$(dirname "$0")"
ROOT=$PWD/..
B=$PWD/build
mkdir -p $B
CC="m68k-linux-gnu-gcc $QLDEF -std=gnu89 -m68000 -mshort -ffreestanding -fno-pic -mstrict-align -fno-store-merging -fno-expensive-optimizations -fno-tree-ch -O2 -fno-ivopts -fno-tree-slsr -fno-tree-scev-cprop -w"
AS="m68k-linux-gnu-as --register-prefix-optional -m68000"
K=$ROOT/src/kernel
INC="-I$ROOT/src/include -I$K"
KC="qlfnt6 qlio qlqdos qlmain proc system clock memory misc tty table stshadow stdmp stprint stfnt stcon qlvdu qlutil qlstub"
OBJS="$B/qlmpx.o $B/qlsys.o"
$AS $K/qlmpx.s -o $B/qlmpx.o
$AS $K/qlsys.s -o $B/qlsys.o
for f in $KC; do $CC $INC -c $K/$f.c -o $B/$f.o; OBJS="$OBJS $B/$f.o"; done
$CC $INC -c $ROOT/src/lib/other/printk.c -o $B/printk.o
LG=$(m68k-linux-gnu-gcc -m68000 -mshort -print-libgcc-file-name)
$AS rt/lgcc.s -o $B/lgcc.o
OBJS="$OBJS $B/printk.o $B/lgcc.o $LG"
./build_lib.sh
./build_sys.sh
L=$B/lib
MM="$L/head.o $(ls $B/mm/*.o | tr '\n' ' ') $L/libc.a $LG"
FS="$L/head.o $(ls $B/fs/*.o | tr '\n' ' ') $L/libc.a $LG"
IN="$L/head.o $B/init/init.o $L/libc.a $LG"
python3 tools/mkimage.py $B/minix.img $K/ql.ld \
  kernel:$(echo $OBJS | tr ' ' ',') mm:$(echo $MM | tr ' ' ',') fs:$(echo $FS | tr ' ' ',') init:$(echo $IN | tr ' ' ',')
# QDOS-side loader (qdos-gcc 16; -u works around the libc.a index defect)
PATH="$HOME/qdos-gcc16/bin:$PATH" qdos-gcc -m68000 -O2 boot/qlboot.c -o $B/qlboot \
  -Wl,-u,.GXLMUL -Wl,-u,.GXULDIV -Wl,-u,.GXULREM -Wl,-u,.GXLDIV -Wl,-u,.GXLREM -Wl,-u,__MT_IPCOM -Wl,-u,__FS_FLUSH -Wl,-u,__FS_POS -Wl,-u,__IO_SBYTE
mkdir -p disk_minix
cp $B/qlboot disk_minix/qlboot
cp $B/minix.img disk_minix/minix_img
echo '10 EXEC flp1_qlboot' > disk_minix/boot

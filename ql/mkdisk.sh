#!/bin/bash
# Pack disk_minix/ into a bootable 720 KB QDOS floppy image: build/minix_720.img
# (write it to a real disk with e.g. `qltools /dev/fd0 ...` / dd, or use it in an emulator)
set -e
cd "$(dirname "$0")"
OUT=build/minix_720.img
. ./rootcmds.sh
# the floppy root is FLOPPYBLOCKS blocks (rootcmds.sh); disk_minix/minix_root is the bigger one
mkdir -p build/fd
CMDS="$FLOPPYCMDS" ./mkroot.sh $FLOPPYBLOCKS build/fd/minix_root >/dev/null
rm -f $OUT
qltools $OUT -fdd MINIX >/dev/null
qltools $OUT -t -W disk_minix/boot disk_minix/qlboot disk_minix/minix_img build/fd/minix_root
qltools $OUT -i
qltools $OUT -d

#!/bin/bash
# Build the root file system image (QDOS file).
# usage: mkroot.sh [BLOCKS [OUTFILE]]   (default 450 blocks -> disk_minix/minix_root)
set -e
cd "$(dirname "$0")"
rm -rf build/rootfs
cp -r rootfs build/rootfs
mv build/rootfs/nodes.txt build/nodes.txt
mkdir -p build/rootfs/bin
for f in bad sh ls cat echo cp mv rm mkdir rmdir ln chmod chown pwd date df du ps mount umount sync kill sleep head wc grep more sort ed od dd tar sed cmp diff mkfs fsck login getty passwd stty uname printroot fmap; do [ -f build/bin/$f ] && cp build/bin/$f build/rootfs/bin/; done
BLOCKS=${1:-450}
OUT=${2:-disk_minix/minix_root}
INODES=$((BLOCKS / 4)); [ $INODES -lt 320 ] && INODES=320
python3 tools/mkminixfs.py $OUT $BLOCKS $INODES build/rootfs build/nodes.txt

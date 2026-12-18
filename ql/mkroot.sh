#!/bin/bash
# Build disk_minix/minix_root: the root file system image (QDOS file).
set -e
cd "$(dirname "$0")"
rm -rf build/rootfs
cp -r rootfs build/rootfs
mv build/rootfs/nodes.txt build/nodes.txt
mkdir -p build/rootfs/bin
for f in bad sh ls cat echo cp mv rm mkdir rmdir ln chmod chown pwd date df du ps mount umount sync kill sleep head wc grep more sort ed od dd tar sed cmp diff mkfs fsck login getty passwd stty uname; do [ -f build/bin/$f ] && cp build/bin/$f build/rootfs/bin/; done
python3 tools/mkminixfs.py disk_minix/minix_root 1440 320 build/rootfs build/nodes.txt

#!/bin/bash
# Build the root file system image (QDOS file).
# usage: mkroot.sh [BLOCKS [OUTFILE]]   (default 520 blocks -> disk_minix/minix_root)
set -e
cd "$(dirname "$0")"
. ./rootcmds.sh
CMDS=${CMDS:-$ROOTCMDS}	# override: CMDS="..." ./mkroot.sh
rm -rf build/rootfs
cp -r rootfs build/rootfs
mkdir -p build/rootfs/dev build/rootfs/mnt build/rootfs/root build/rootfs/tmp	# empty dirs are not kept by git
mv build/rootfs/nodes.txt build/nodes.txt
python3 tools/mkpsdb.py build/rootfs/etc/psdatabase	# addresses of the kernel/mm/fs tables for ps
mkdir -p build/rootfs/bin
for f in $CMDS; do
	if [ -f build/bin/$f ]; then cp build/bin/$f build/rootfs/bin/
	else echo "mkroot: warning: build/bin/$f is missing, not in the image" >&2; fi
done
BLOCKS=${1:-520}
OUT=${2:-disk_minix/minix_root}
INODES=$((BLOCKS / 4)); [ $INODES -lt 320 ] && INODES=320
python3 tools/mkminixfs.py $OUT $BLOCKS $INODES build/rootfs build/nodes.txt

#!/bin/bash
# Build the CAD (QL_ACad) for MGR: build/cad/usr, which mkusr.sh puts in /usr of the WIN image.
# usage: build_cad.sh      (after build_usr.sh, which also runs it)
#   CADPULL=0       do not bring what is new in QL_ACad (cad_pull.sh)
#   CADDIR=~/src/QL_ACad   build that working copy, with its changes without a commit, not extras/cad
# The CAD is developed in QL_ACad, not in extras/cad.  Its part for Minix is tools/build_minix.py:
# doc/CAD.md says what it gets and what it has to leave.
cd "$(dirname "$0")"
OUT=$PWD/build/cad
if [ -n "$CADDIR" ]; then
	[ -f "$CADDIR/src/cad.h" ] || { echo "build_cad: FAIL: CADDIR=$CADDIR is not QL_ACad"; exit 1; }
else
	CADDIR=../extras/cad
	[ "$CADPULL" = 0 ] || ./cad_pull.sh || { echo "build_cad: FAIL: cad_pull"; exit 1; }
fi
rm -rf $OUT/usr		# an old CAD must not get in the image
if [ ! -d "$CADDIR" ]; then echo "build_cad: there is no extras/cad; the image goes without CAD"; exit 0; fi
CADDIR=$(cd "$CADDIR" && pwd)
if [ ! -f "$CADDIR/tools/build_minix.py" ]; then
	echo "build_cad: this QL_ACad is not for Minix yet (no tools/build_minix.py); the image goes without CAD"
	exit 0
fi
mkdir -p $OUT/usr
if ! MINIX=$(cd .. && pwd) CADOUT=$OUT python3 "$CADDIR/tools/build_minix.py"; then
	rm -rf $OUT/usr; echo "build_cad: FAIL: build_minix.py"; exit 1
fi
[ -f $OUT/usr/bin/cad ] || { rm -rf $OUT/usr; echo "build_cad: FAIL: build_minix.py did not make usr/bin/cad"; exit 1; }
chmod 755 $OUT/usr/bin/*
echo "build_cad: ok ($(stat -c %s $OUT/usr/bin/cad) bytes)"

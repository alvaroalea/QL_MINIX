#!/bin/bash
# Build MGR's client library (libmgr.a) and some clients for Minix/QL: build/mgr/libmgr.a, build/bin/<clients>.
# usage: build_mgrclients.sh      (run build_mgrlib.sh first: libmgrcompat.a, libbitblit.a)
cd "$(dirname "$0")"
M=../mgr/src/src
U=../mgr/usr
O=build/mgr/obj_cli
mkdir -p $O build/bin
LG=$(m68k-linux-gnu-gcc -m68000 -mshort -print-libgcc-file-name)
CF="-std=gnu89 -U__STDC__ -D_POSIX_SOURCE -D_MINIX -DQLMINIX -m68000 -mshort -ffreestanding -include sys/types.h -fno-pic -fno-ivopts -fno-tree-slsr -fno-tree-scev-cprop -fno-store-merging -fno-expensive-optimizations -fno-tree-ch -mstrict-align -O1 -w -nostdinc -D__FreeBSD__ -include qlcompat.h -I mgr/compat -I../src/include -I$M/libbitblit/ql -I$U/include -DHFONTDIR=\"/usr/mgr/hfont\""
objs=; bad=0
for f in $M/libmgr/*.c; do
  b=$(basename $f .c)
  if m68k-linux-gnu-gcc $CF -c $f -o $O/$b.o 2>$O/$b.err; then objs="$objs $O/$b.o"; else bad=$((bad+1)); echo "libmgr FAIL $b: $(grep -m1 error $O/$b.err)"; fi
done
rm -f build/mgr/libmgr.a; m68k-linux-gnu-ar rcs build/mgr/libmgr.a $objs
CLIENTS=${CLIENTS:-"examples/bounce examples/grid examples/hilbert examples/cycle examples/walk misc/show misc/set_console"}
for c in $CLIENTS; do
  n=$(basename $c)
  if m68k-linux-gnu-gcc $CF -c $M/clients/$c.c -o $O/c_$n.o 2>$O/c_$n.err && \
     python3 tools/mkexe.py build/bin/$n build/lib/crtso.o $O/c_$n.o build/mgr/libmgr.a build/mgr/libbitblit.a build/mgr/libmgrcompat.a build/lib/libc.a $LG 2>$O/c_$n.lerr; then
    echo "client $n ok"
  else bad=$((bad+1)); echo "client $n FAIL: $(grep -m1 -E 'error|undefined' $O/c_$n.err $O/c_$n.lerr)"; fi
done
echo "build_mgrclients: $bad failures"

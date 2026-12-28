#!/bin/bash
# Build MGR's client library (libmgr.a) and some clients for Minix/QL: build/mgr/libmgr.a, build/bin/<clients>.
# usage: build_mgrclients.sh      (run build_mgrlib.sh first: libmgrcompat.a, libbitblit.a)
cd "$(dirname "$0")"
M=../mgr/src/src
U=../mgr/usr
O=build/mgr/obj_cli
mkdir -p $O build/bin
LG=$(m68k-linux-gnu-gcc -m68000 -mshort -print-libgcc-file-name)
CF="-std=gnu89 -D_POSIX_SOURCE -D_MINIX -DQLMINIX -DQLCLIENT -m68000 -mshort -ffreestanding -include sys/types.h -fno-pic -fno-ivopts -fno-tree-slsr -fno-tree-scev-cprop -fno-store-merging -fno-expensive-optimizations -fno-tree-ch -mstrict-align -O1 -w -nostdinc -D__FreeBSD__ -include qlcompat.h -I mgr/compat -I../src/include -I$M/libbitblit/ql -I$U/include -DHFONTDIR=\"/usr/mgr/hfont\""
# vfprintf and printf with %e %f %g (ql/lib; linked only into the clients that need vfprintf, the others and the server keep the small Minix doprintf)
LF="-std=gnu89 -U__STDC__ -D_POSIX_SOURCE -D_MINIX -m68000 -mshort -ffreestanding -fno-pic -fno-ivopts -fno-tree-slsr -fno-tree-scev-cprop -fno-store-merging -fno-expensive-optimizations -fno-tree-ch -mstrict-align -O2 -w -I../src/include"
for f in vfprintf doprintf fpfmt strtod; do tools/mcc $LF -c lib/$f.c -o $O/lib_$f.o || exit 1; done
# soft-float for the plain 68000 (libgcc's comparisons are 68020 code: bsr.l), see rt/softdf.c; in a library, only linked if needed
tools/mcc $LF -c rt/softdf.c -o $O/softdf.o || exit 1
rm -f build/mgr/libsoftdf.a; m68k-linux-gnu-ar rcs build/mgr/libsoftdf.a $O/softdf.o
LG="build/mgr/libsoftdf.a $LG"
objs=; bad=0
for f in $M/libmgr/*.c; do
  b=$(basename $f .c)
  if tools/mcc $CF -c $f -o $O/$b.o 2>$O/$b.err; then objs="$objs $O/$b.o"; else bad=$((bad+1)); echo "libmgr FAIL $b: $(grep -m1 error $O/$b.err)"; fi
done
rm -f build/mgr/libmgr.a; m68k-linux-gnu-ar rcs build/mgr/libmgr.a $objs
# DIR/SOURCE[+SOURCE...][:NAME[:HEAP]]: the sources are in clients/DIR, NAME is the command (default: the first
# source) and HEAP the memory for stack and malloc.  NAME can be DIR/NAME: /usr/mgr/DIR.
# mgr/MGR4QL_MINIX.md, section 17, has the list of the clients that are left out and why.
ALL="examples/bounce examples/grid examples/hilbert examples/cycle examples/walk examples/mgreyes examples/grav examples/oclose
examples/stringart+art_data misc/show misc/set_console misc/rotate misc/fontinfo icon/zoom
portable/simple/browse portable/simple/clock portable/simple/clock2 portable/simple/clock3 portable/simple/mclock portable/simple/mgrsclock
portable/simple/close portable/simple/cut:mgrcut portable/simple/pilot portable/simple/startup portable/simple/resetwin portable/simple/window_print
portable/simple/iconmail portable/simple/mgrmail portable/simple/mgrbiff portable/simple/mgrmode
portable/simple/mgrshowfont portable/simple/mgrview::0x9000 portable/simple/mnew portable/simple/mvi portable/simple/mless
portable/simple/ismgrterm portable/simple/nonmgrterm portable/simple/set_termcap portable/simple/squeeze portable/simple/unsqueeze
portable/simple/pbmrawtomgr::0x6000 portable/simple/pgmrawtomgr portable/simple/ppmrawtomgr
portable/simple/bdftomgr::0x9000 portable/simple/mgrfont2vga::0x5000 portable/simple/vgafont2mgr::0x5000
portable/text2font/text2font::0x12000 portable/text2font/font2text::0x12000
portable/ico/ico::0x6000 portable/ify/ify::0x5000 portable/ify/setname portable/hpmgr/hpmgr+getpty portable/mgrplot/mgrplot+subs
portable/mgrsketch/mgrsketch portable/mphoon/mphoon+phase+minix+qlmoon::0x7000 portable/xbd/xbd+shared+field+scores:mgrbd
bitblit/simple/screendump::0x7000 bitblit/simple/snap::0x7000 bitblit/simple/mgrmag::0x7000 bitblit/simple/mgrlock::0x7000
Misc/ak_eyes Misc/epsfilter Misc/tjfilter Misc/hp_raster Misc/lasergrafix
tests/event:tests/event tests/half:tests/half tests/many:tests/many tests/spot:tests/spot tests/test_menu:tests/test_menu tests/trans:tests/trans"
CLIENTS=${CLIENTS:-$ALL}
tools/mcc $LF -c lib/math.c -o $O/lib_math.o || exit 1
FMT="$O/lib_vfprintf.o $O/lib_doprintf.o $O/lib_fpfmt.o $O/lib_strtod.o"
mkdir -p build/mgr/client/tests
CF="$CF -DMGR -DSCREEN_DEV=\"/dev/vdu\" -DLIB=\"/usr/games/lib/mgrbd\" -I$M/clients/movie"
tools/mcc $CF -c mgr/compat/itimer.c -o $O/itimer.o && python3 tools/mkexe.py build/mgr/client/itimer -s 0x800 build/lib/crtso.o $O/itimer.o build/mgr/libmgrcompat.a build/lib/libc.a $LG || bad=$((bad+1))
tools/mcc $CF -c mgr/compat/menu.c -o $O/menu.o && python3 tools/mkexe.py build/bin/menu -s 0x3000 build/lib/crtso.o $O/menu.o build/mgr/libmgr.a build/mgr/libmgrcompat.a build/lib/libc.a $LG || bad=$((bad+1))
for c in $CLIENTS; do
  IFS=: read -r src n heap <<< "$c"
  dir=$(dirname "$src"); srcs=$(basename "$src"); srcs=${srcs//+/ }
  : ${n:=${srcs%% *}} ${heap:=0x3000}
  case $n in */*) out=build/mgr/client/$n;; *) out=build/bin/$n;; esac
  l=$O/c_$(basename $n); objs=; fail=
  : > $l.err; : > $l.lerr
  for s in $srcs; do
    tools/mcc $CF -fcommon -I$M/clients/$dir -c $M/clients/$dir/$s.c -o ${l}_$s.o 2>>$l.err || fail=1
    objs="$objs ${l}_$s.o"
  done
  case $n in zoom) objs="$objs $FMT";; mgrsketch|mphoon) objs="$objs $O/lib_math.o";; esac	# vfprintf and math.h (not in the Minix libc)
  if [ -z "$fail" ] && python3 tools/mkexe.py $out -s $heap build/lib/crtso.o $objs build/mgr/libmgr.a build/mgr/libbitblit.a build/mgr/libmgrcompat.a build/lib/libc.a $LG 2>$l.lerr; then
    echo "client $n ok"
  else bad=$((bad+1)); echo "client $n FAIL: $(grep -h -m2 -E 'error|undefined' $l.err $l.lerr)"; fi
done
echo "build_mgrclients: $bad failures"
[ $bad = 0 ]

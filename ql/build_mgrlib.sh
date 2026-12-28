#!/bin/bash
# Build MGR's bit-blit library for Minix/QL: build/mgr/libbitblit.a (+ the test program build/bin/test_bitblit).
# usage: build_mgrlib.sh
cd "$(dirname "$0")"
B=../mgr/src/src/libbitblit
O=build/mgr/obj
mkdir -p $O build/bin
LG=$(m68k-linux-gnu-gcc -m68000 -mshort -print-libgcc-file-name)
CF="-std=gnu89 -U__STDC__ -D_POSIX_SOURCE -D_MINIX -m68000 -mshort -ffreestanding -fno-pic -fno-ivopts -fno-tree-slsr -fno-tree-scev-cprop -fno-store-merging -fno-expensive-optimizations -fno-tree-ch -mstrict-align -O1 -w -DQL_ASM -I../src/include -I$B/ql -I$B/seqbitmap -Imgr/compat -I../mgr/usr/include -include sys/types.h"
objs=
for f in ql/ql ql/bit_blit ql/bit_on ql/bit_point ql/bit_line ql/bit_bytescr ql/bit_cursor ql/bit_destroy bitmap/bit_alloc bitmap/bit_create bitmap/bit_open bitmap/bitmaphead seqbitmap/bit_load seqbitmap/bit_save seqbitmap/bitmapread seqbitmap/bitmapwrite; do
	o=$O/$(basename $f).o
	tools/mcc $CF -c $B/$f.c -o $o || { echo "FAIL $f"; exit 1; }
	objs="$objs $o"
done
m68k-linux-gnu-as --register-prefix-optional -m68000 $B/ql/ql_asm.s -o $O/ql_asm.o || { echo FAIL ql_asm; exit 1; }
objs="$objs $O/ql_asm.o"
rm -f build/mgr/libbitblit.a
m68k-linux-gnu-ar rcs build/mgr/libbitblit.a $objs
tools/mcc $CF -c $B/ql/test_bitblit.c -o $O/test_bitblit.o || exit 1
python3 tools/mkexe.py build/bin/test_bitblit build/lib/crtso.o $O/test_bitblit.o build/mgr/libbitblit.a build/lib/libc.a $LG || exit 1
tools/mcc $CF -c test/blitdemo.c -o $O/blitdemo.o || exit 1
python3 tools/mkexe.py build/bin/blitdemo build/lib/crtso.o $O/blitdemo.o build/mgr/libbitblit.a build/lib/libc.a $LG || exit 1
tools/mcc $CF -c test/blitbench.c -o $O/blitbench.o || exit 1
python3 tools/mkexe.py build/bin/blitbench build/lib/crtso.o $O/blitbench.o build/mgr/libbitblit.a build/lib/libc.a $LG || exit 1
tools/mcc $CF -c mgr/compat/select.c -o $O/select.o || exit 1
tools/mcc $CF -c mgr/compat/qlcompat.c -o $O/qlcompat.o || exit 1
tools/mcc $CF -c mgr/compat/qltermios.c -o $O/qltermios.o || exit 1
tools/mcc $CF -c mgr/compat/qlclient.c -o $O/qlclient.o || exit 1
rm -f build/mgr/libmgrcompat.a; m68k-linux-gnu-ar rcs build/mgr/libmgrcompat.a $O/qlclient.o $O/select.o $O/qlcompat.o $O/qltermios.o
tools/mcc $CF -c test/ptytest.c -o $O/ptytest.o || exit 1
python3 tools/mkexe.py build/bin/ptytest build/lib/crtso.o $O/ptytest.o build/mgr/libmgrcompat.a build/lib/libc.a $LG || exit 1
echo "build_mgrlib: ok"

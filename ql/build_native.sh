#!/bin/bash
# Build libc for the *native* toolchain (as + ld running inside Minix/QL):
# gcc -S, then ql/vasm `as` (host build) into Minix a.out objects, archived
# with the Minix ar format.  Output: build/native/{crtso.o,head.o,libc.a}
# usage: build_native.sh        (needs `make -C vasm` first)
set -e
cd "$(dirname "$0")"
S=../src
B=build/native
AS=${AS:-/tmp/vasm-host/as}
mkdir -p $B/obj
CF="-std=gnu89 -U__STDC__ -D_POSIX_SOURCE -D_MINIX -m68000 -mshort -ffreestanding -fno-pic -fno-ivopts -fno-tree-slsr -fno-tree-scev-cprop -fno-store-merging -fno-expensive-optimizations -fno-tree-ch -mstrict-align -w -I$S/include"
rm -f $B/obj/*.o $B/libc.a
n=0
# ql/lib/*.c replace src/lib/other/doprintf.c (adds %e %f %g) and src/lib/ansi/sincos.c (7 digit sin/cos)
# and add vfprintf, strtod, atof and the rest of <math.h>; gcc's soft-float calls are renamed to ours
for f in $S/lib/ansi/*.c $S/lib/posix/*.c $S/lib/other/*.c lib/*.c; do
	case $f in $S/lib/other/doprintf.c|$S/lib/ansi/sincos.c|lib/math.c) continue;; esac
	o=$B/obj/$(basename $f .c)
	opt=-O2
	case $f in */regsub.c) opt=-O0;; esac
	m68k-linux-gnu-gcc $CF $opt -S $f -o $o.s
	sed -i -f rt/c68fp.sed $o.s
	$AS -Fminix -o $o.o $o.s 2>&1 | grep -E "^(error|fatal)" || true
	[ -f $o.o ] || echo "AS FAIL $f"
	n=$((n+1))
done
# math.c: one object per function (trig = sin cos tan) so that a program links only what it calls
for g in fabs modf floor ceil ldexp frexp fmod sqrt exp log log10 pow trig atan atan2 asin acos sinh cosh tanh; do
	case $g in trig) D="-DM_sin=1 -DM_cos=1 -DM_tan=1";; *) D="-DM_$g=1";; esac
	o=$B/obj/m_$g
	m68k-linux-gnu-gcc $CF -O2 -DM_ALL=0 $D -S lib/math.c -o $o.s
	sed -i -f rt/c68fp.sed $o.s
	$AS -Fminix -o $o.o $o.s 2>&1 | grep -E "^(error|fatal)" || true
	[ -f $o.o ] || echo "AS FAIL math $g"
done
# soft-float for c68 (see rt/softdf.c) and its comparison glue (as68 syntax, needs build/host/as68)
m68k-linux-gnu-gcc $CF -O2 -DC68FP -S rt/softdf.c -o $B/obj/softdf.s
$AS -Fminix -o $B/obj/softdf.o $B/obj/softdf.s 2>&1 | grep -E "^(error|fatal)" || true
[ -f $B/obj/softdf.o ] || echo "AS FAIL softdf"
if [ -x build/host/as68 ]; then build/host/as68 rt/as68/c68fp.s -o $B/obj/c68fp.o; else echo "no build/host/as68: c68fp.o skipped"; fi
for f in rt/*.s; do $AS -Fminix -o $B/obj/$(basename $f .s).o $f 2>&1 | grep -E "^(error|fatal)" || true; done
cp $B/obj/crtso.o $B/obj/head.o $B
python3 tools/mkar.py $B/libc.a $(ls $B/obj/*.o | grep -v -E '/(head|crtso)\.o$')
ls -l $B/libc.a

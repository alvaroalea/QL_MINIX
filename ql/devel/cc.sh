#!/bin/sh
# cc - C compiler driver for Minix/QL:  cpp | c68 | as68 | ld
#   cc [-c] [-S] [-E] [-o out] [-Dname[=v]] [-Uname] [-Idir] [-lname] file.c|.s|.o ...
INC=/usr/include
LIB=/usr/lib
T=/tmp/cc$$
CPP=
OUT=
STOP=
OBJS=
LIBS=
C68=c68
trap 'S=$?; rm -f $T.i $T.s $T.o $T.c68; exit $S' 0
trap 'exit 1' 1 2 15
# C68MEM=bytes: heap+stack for c68 (default is whatever the binary has, 60000); raise it for
# big sources, lower it on small machines.
if test -n "$C68MEM"
then	cp /usr/bin/c68 $T.c68 && chmem =$C68MEM $T.c68 >/dev/null && C68=$T.c68
fi
while test $# != 0
do
	case $1 in
	-c)	STOP=c;;
	-S)	STOP=S;;
	-E)	STOP=E;;
	-o)	OUT=$2; shift;;
	-D*|-I*|-U*)	CPP="$CPP $1";;
	-l*)	LIBS="$LIBS $LIB/lib`expr $1 : '-l\(.*\)'`.a";;
	-*)	;;
	*.c)	b=`basename $1 .c`
		cpp -D_MINIX -D_POSIX_SOURCE $CPP -I$INC $1 $T.i || exit 1
		if test "$STOP" = E
		then	cat $T.i
		else	$C68 -int=16 $T.i $T.s || exit 1
			if test "$STOP" = S
			then	cp $T.s ${OUT-$b.s}
			else	as68 $T.s -o $b.o || exit 1
				OBJS="$OBJS $b.o"
				DEL="$DEL $b.o"
			fi
		fi
		;;
	*.s)	b=`basename $1 .s`
		as68 $1 -o $b.o || exit 1
		OBJS="$OBJS $b.o"
		DEL="$DEL $b.o"
		;;
	*)	OBJS="$OBJS $1";;
	esac
	shift
done
if test "$STOP" = c
then	if test "$OUT" != "" -a "$OBJS" != ""
	then	mv $OBJS $OUT
	fi
	exit 0
fi
test "$STOP" != "" && exit 0
ld -S ${CCSTACK-32000} -o ${OUT-a.out} $LIB/crtso.o $OBJS $LIBS $LIB/c68rt.o $LIB/libc.a || exit 1
rm -f $DEL

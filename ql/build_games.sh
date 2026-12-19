#!/bin/bash
# Build the BSD games (../BSDGames) for Minix/QL into build/games/<name>; data files go to build/games.lib/
# (mkusr.sh installs them as /usr/games and /usr/games/lib).
# usage: build_games.sh [game...]      (default: every game that is known to build)
cd "$(dirname "$0")"
G=../BSDGames
GC=games/compat
L=build/lib
O=build/games.obj
mkdir -p build/games build/games.lib $O build/bin
LG=$(m68k-linux-gnu-gcc -m68000 -mshort -print-libgcc-file-name)
CF="-std=gnu89 -U__STDC__ -D_POSIX_SOURCE -D_MINIX -DQLMINIX -m68000 -mshort -ffreestanding -fno-pic -fno-ivopts -fno-tree-slsr -fno-tree-scev-cprop -fno-store-merging -fno-expensive-optimizations -fno-tree-ch -fno-tree-forwprop -mstrict-align -fcommon -w -nostdinc -I../2.11bsd/usr.lib/libcurses -I../src/include -I$GC -include sys/types.h -include $GC/compat.h"
OPT=${GOPT:--Os}
cc() { m68k-linux-gnu-gcc $CF $OPT "$@"; }

compat() {
	# libgames.a: what the games need beyond libc (only the members that are referenced get linked)
	local objs=
	for f in compat compat_tty compat_math compat_printf; do cc -DCOMPAT_PLAIN_PRINTF -c $GC/$f.c -o $O/$f.o || return 1; objs="$objs $O/$f.o"; done
	# soft-float for the plain 68000 (libgcc's is 68020/68881 code), see rt/softdf.c
	m68k-linux-gnu-gcc ${CF%% -include*} -O2 -c rt/softdf.c -o $O/softdf.o || return 1
	rm -f $O/libgames.a; m68k-linux-gnu-ar rcs $O/libgames.a $objs $O/softdf.o
}

# link NAME STACK objs...   (objects in $O/NAME/)
link() {
	local n=$1 st=$2; shift 2
	python3 tools/mkexe.py build/games/$n -s $st $L/crtso.o "$@" $O/libcurses.a $O/libgames.a $L/libc.a $LG 2>$O/$n/link.err \
		|| { echo "LINK FAIL $n"; grep -v "^$" $O/$n/link.err | tail -2 | cut -c1-200; tools/undef.sh $n; return 1; }
	echo "ok $n ($(stat -c %s build/games/$n) bytes)"
}
# compile NAME srcdir file... [-- extra cflags]
compile() {
	local n=$1 d=$2; shift 2; mkdir -p $O/$n; OBJS=
	for f in "$@"; do
		cc $EXTRA -I$d -c $d/$f.c -o $O/$n/$f.o 2>$O/$n/$f.err || { echo "CC FAIL $n/$f"; head -8 $O/$n/$f.err; return 1; }
		OBJS="$OBJS $O/$n/$f.o"
	done
}

game_adventure() {
	local d=$G/adventure T=$O/adventure
	mkdir -p $T
	# data.c: made on the host with the same random() the game uses to decrypt it; split in two (-mshort: objects < 32 KB)
	gcc -w -Drandom=qlrandom -Dsrandom=qlsrandom -o $T/setup $d/setup.c $GC/host_rand.c || return 1
	$T/setup $d/glorkz > $T/data_host.c || return 1
	python3 - $T/data_host.c $T/data.c <<'PY' || return 1
import re, sys
b = [int(x, 16) for x in re.findall(r'0x([0-9a-f]{2})', open(sys.argv[1]).read())]
b = b[:-1] if b[-1] == 0 else b   # setup ends the array with a terminating 0
n = 30000
# GCC lays variables out in reverse order of definition: lengths first, then part 2, then part 1
with open(sys.argv[2], 'w') as f:
    f.write('unsigned data_len1 = %d, data_len2 = %d;\n' % (n, len(b) - n))
    for name, part in (('data_file2', b[n:]), ('data_file1', b[:n])):
        f.write('char %s[] = {\n' % name + ',\n'.join(','.join('0x%02x' % x for x in part[i:i+16]) for i in range(0, len(part), 16)) + '\n};\n')
PY
	EXTRA="-fno-toplevel-reorder" compile adventure $d main init subr vocab wizard io done save crc || return 1
	cc -I$d -c $T/data.c -o $T/data.o || return 1
	link adventure 0x12000 $OBJS $T/data.o
}

game_hack() {
	local d=$G/hack T=$O/hack
	mkdir -p $T build/games.lib/hack
	sed 's|@hack_dir@|/usr/games/lib/hack|' $d/pathnames.h.in > $T/pathnames.h
	gcc -w -I$d -I$T -o $T/makedefs $d/makedefs.c && $T/makedefs $d/def.objects.h > $T/hack.onames.h || return 1
	local src=$(cd $d && ls *.c | sed 's/\.c$//' | grep -v '^makedefs$')
	EXTRA="-I$T -DSHAREDIR=\"/usr/games/lib/hack/\"" compile hack $d $src || return 1
	link hack 0x6000 $OBJS || return 1
	cp $d/data $d/help $d/hh $d/rumors build/games.lib/hack/
	: > build/games.lib/hack/record; : > build/games.lib/hack/perm	# score file and lock file
}

game_trek() {
	local d=$G/trek T=$O/trek
	mkdir -p $T
	local src=$(cd $d && ls *.c | sed 's/\.c$//')
	EXTRA= compile trek $d $src || return 1
	link trek 0x4000 $OBJS
}

# pathnames.h for the games that have a pathnames.h.in: data files go to /usr/games/lib
mkpath() {	# mkpath DIR
	mkdir -p $O/$1
	sed -e 's|@pager@|/bin/more|; s|@gamesdir@|/usr/games|; s|@libexecdir@|/usr/games/lib|' \
	    -e 's|@\([a-z]*\)_dir@|/usr/games/lib/\1|; s|@\([a-z]*\)_\([a-z]*file\)@|/usr/games/lib/\1.\2|' $G/$1/pathnames.h.in > $O/$1/pathnames.h
}

# libcurses.a: the 2.11BSD curses (../2.11bsd/usr.lib/libcurses): termcap based and written for 16-bit ints.
# Games that include <curses.h> get its header (-I before ../src/include; Minix's own curses.c in libc is not complete enough).
CURSES=../2.11bsd/usr.lib/libcurses
libcurses() {
	local f objs= T=$O/curses
	mkdir -p $T
	for f in $(cd $CURSES && ls *.c | sed 's/\.c$//' | grep -v -E '^(test|tstp)$'); do
		cc -DNOSCCS -include string.h -include termcap.h -include unistd.h -I$CURSES -c $CURSES/$f.c -o $T/$f.o 2>$T/$f.err || { echo "CC FAIL curses/$f"; head -5 $T/$f.err; return 1; }
		objs="$objs $T/$f.o"
	done
	rm -f $O/libcurses.a; m68k-linux-gnu-ar rcs $O/libcurses.a $objs
}

# simple NAME [DIR [stack [extra cflags]]]: every *.c of BSDGames/DIR (default DIR = NAME) linked as NAME
simple() {
	local n=$1 dd=${2:-$1} st=${3:-0x4000} d
	d=$G/$dd; mkdir -p $O/$n
	[ -f $d/pathnames.h.in ] && { mkpath $dd; EXTRA="-I$O/$dd $4"; } || EXTRA="$4"
	local src=$(cd $d && ls *.c | sed 's/\.c$//' | grep -v -E "^(${SKIP:-@})$")
	compile $n $d $src || return 1
	link $n $st $OBJS
}
for g in arithmetic bcd caesar morse number pig ppt pom random primes; do eval "game_$g() { simple $g; }"; done
game_monop() {	# cards.pck is made on the host (initdeck); its format is already big-endian
	local d=$G/monop T=$O/monop
	mkdir -p $T/sys build/games.lib && cp $G/include/sys/endian.h $T/sys/
	gcc -w -I$T -include sys/types.h -o $T/initdeck $d/initdeck.c && $T/initdeck $d/cards.inp build/games.lib/monop.cardsfile >/dev/null || return 1
	SKIP="initdeck|malloc" simple monop monop 0x6000
}
game_tetris() { simple tetris tetris 0x4000 -DQL_POLL_READ && : > build/games.lib/tetris.scorefile; }
game_worm() { simple worm worm 0x4000; }
game_rain() { simple rain rain 0x4000; }
game_snake() { simple snake snake/snake 0x4000 && : > build/games.lib/snake.scorefile; }
game_backgammon() {	# backgammon (common_source + backgammon) and the tutor (teachgammon)
	local d=$G/backgammon c=$G/backgammon/common_source
	EXTRA="-DV7 -I$c -I$d/backgammon -DEXEC_PATH=\"/usr/games/backgammon\" -DTEACH_PATH=\"/usr/games/teachgammon\"" compile bgcommon $c $(cd $c && ls *.c | sed 's/\.c$//') || return 1
	local common=$OBJS
	EXTRA="-DV7 -I$c -I$d/backgammon" compile backgammon $d/backgammon $(cd $d/backgammon && ls *.c | sed 's/\.c$//') || return 1
	link backgammon 0x4000 $OBJS $common || return 1
	EXTRA="-DV7 -I$c -I$d/teachgammon" compile teachgammon $d/teachgammon $(cd $d/teachgammon && ls *.c | sed 's/\.c$//') || return 1
	link teachgammon 0x4000 $OBJS $common
}
game_robots() { simple robots robots 0x4000 "-DFANCY -DMAX_PER_UID=5" && : > build/games.lib/robots.scorefile; }
game_nbtest() { SKIP="cursetest|tickt" simple nbtest ../ql/games/test; }
game_cursetest() { SKIP="nbtest|tickt" simple cursetest ../ql/games/test; }
game_atc() {	# grammar.y / lex.l are run through bison/flex on the host
	local PWD0=$PWD
	local d=$G/atc T=$O/atc
	mkdir -p $T build/games.lib/atc; mkpath atc
	(cd $T && bison -y -d $PWD0/$d/grammar.y && mv y.tab.c grammar.c && mv y.tab.h grammar.h && flex -o lex.c $PWD0/$d/lex.l) || return 1
	local src=$(cd $d && ls *.c | sed 's/\.c$//')
	EXTRA="-I$T -DSYSV -DYY_NO_UNPUT -DYY_NO_INPUT" compile atc $d $src || return 1
	local o=$OBJS f
	for f in grammar lex; do
		cc -I$T -I$d -DSYSV -DYY_NO_UNPUT -DYY_NO_INPUT -DYY_BUF_SIZE=1024 -DYYINITDEPTH=40 -DYYMAXDEPTH=200 -c $T/$f.c -o $T/$f.o 2>$T/$f.err || { echo "CC FAIL atc/$f"; head -8 $T/$f.err; return 1; }
		o="$o $T/$f.o"
	done
	link atc 0x6000 $o || return 1
	for f in $d/games/*; do case $f in *Makefrag) ;; *) cp $f build/games.lib/atc/;; esac; done
	: > build/games.lib/atc.scorefile
}
game_hangman() {	# word list: 1500 lower-case words of 5-10 letters from the host's dictionary
	simple hangman hangman 0x4000 || return 1
	mkdir -p build/games.lib
	grep -E '^[a-z]{5,10}$' /usr/share/dict/words | awk 'NR%40==0' | head -1500 > build/games.lib/hangman.wordsfile
}
game_mille() { SKIP=table simple mille mille 0x6000; }	# table.c is a stand-alone tool
game_gomoku() { simple gomoku gomoku 0x4000; }
game_cribbage() { simple cribbage cribbage 0x4000; }
game_battlestar() { simple battlestar battlestar 0x6000 && : > build/games.lib/battlestar.scorefile; }
game_wump() { simple wump && cp $G/wump/wump.info build/games.lib/wump.infofile; }
game_fish() { simple fish && cp $G/fish/fish.instr build/games.lib/fish.instrfile; }
game_quiz() { simple quiz && mkdir -p build/games.lib/quiz && cp $G/quiz/datfiles/* build/games.lib/quiz/; }

[ -f $L/libc.a ] || ./build_lib.sh >/dev/null || exit 1
compat || exit 1
libcurses || exit 1
GAMES=${*:-adventure hack trek arithmetic bcd caesar morse number pig ppt pom random primes wump fish quiz monop backgammon robots atc}
FAIL=
for g in $GAMES; do game_$g || FAIL="$FAIL $g"; done
echo "build_games: done; failures:${FAIL:- none}"

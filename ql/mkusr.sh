#!/bin/bash
# Populate DEST with the contents of the /usr file system (used by mkwin).
#   /usr/bin           every compiled command that is not in the root /bin (rootcmds.sh)
#   /usr/games         BSD games (build_games.sh), data in /usr/games/lib
#   /usr/lib           dictionary (spell), fortune.dat, tmac/ (nroff macros), ...
#   /usr/man     manual pages (man archive man1 + index, see mkman.py)
#   /usr/tmp /usr/adm /usr/spool/uucp  scratch, accounting, kermit lock files (elvis keeps its temporary files in /usr/tmp)
# usage: mkusr.sh DEST
set -e
cd "$(dirname "$0")"
DEST=${1:?usage: mkusr.sh DEST}
. ./rootcmds.sh
rm -rf $DEST; mkdir -p $DEST; [ -d rootfs/usr ] && cp -r rootfs/usr/. $DEST
mkdir -p $DEST/bin $DEST/lib $DEST/tmp $DEST/adm $DEST/man $DEST/spool/uucp
for f in build/bin/*; do n=$(basename $f)
	case " $ROOTCMDS $NOTUSR " in *" $n "*) ;; *) cp $f $DEST/bin/;; esac
done
cp build/bin/test "$DEST/bin/["	# test looks at its own name
# MGR (build_mgr.sh): fonts, icons and menus in /usr/mgr
if [ -d ../mgr/usr/font ]; then
	mkdir -p $DEST/mgr/font $DEST/mgr/icon $DEST/mgr/menus
	for f in apeaus-8x8 sail6x8 tiny4x7 vga-rom-8x8 cp850-8x8 is8859-1-8x8 apeaus-8x14; do cp ../mgr/usr/font/$f $DEST/mgr/font/ 2>/dev/null || true; done
	cp ../mgr/usr/icon/* $DEST/mgr/icon/ 2>/dev/null || true
	cp mgr/COPYRIGHT $DEST/mgr/
	cp -r ../mgr/usr/icon/mclock $DEST/mgr/icon/
	python3 tools/mgrscale.py ../mgr/usr/icon/mgrbd $DEST/mgr/icon/mgrbd 14 9	# mgrbd: 35x26 squares in 512x256
	mkdir -p $DEST/games/lib/mgrbd $DEST/spool/mail
	cp ../mgr/src/src/clients/portable/xbd/xbdlev0* ../mgr/src/src/clients/portable/xbd/default $DEST/games/lib/mgrbd/
	: > $DEST/games/lib/mgrbd/scores
	for f in bury cursor font loadfont shape showfont square; do cp ../mgr/src/src/clients/portable/sh/$f $DEST/bin/; chmod 755 $DEST/bin/$f; done
	cp ../mgr/src/src/clients/portable/mgrplot/plot.ex $DEST/mgr/
	[ ! -d build/mgr/client ] || cp -r build/mgr/client/. $DEST/mgr/	# itimer (setitimer of the clients) and tests/
	for f in mgr.big memprobe; do [ ! -f build/mgr/$f ] || cp build/mgr/$f $DEST/mgr/; done	# see build_mgr.sh
	cp ../mgr/usr/menus/*.menu $DEST/mgr/menus/ 2>/dev/null || true
fi
[ ! -d build/cad/usr ] || cp -r build/cad/usr/. $DEST/	# the CAD and its files (build_cad.sh)
# BSD games (build_games.sh): /usr/games, data files in /usr/games/lib
mkdir -p $DEST/games/lib
cp build/games/* $DEST/games/ 2>/dev/null || true
[ -d build/games.lib ] && cp -r build/games.lib/. $DEST/games/lib/
./mkdict.sh $DEST/lib/dictionary || true	# word list for spell (needs the host's /usr/share/dict)
./mkfortune.sh $DEST/lib/fortune.dat || true	# from the 4.3BSD fortunes in ../2.11bsd
[ -d usrlib ] && cp -r usrlib/. $DEST/lib/
# native C compiler (build_devel.sh): /usr/include, /usr/lib/{crtso.o,libc.a,c68rt.o}
[ -d build/devel ] && cp -r build/devel/. $DEST/
[ -x ./mkman.py ] && ./mkman.py $DEST/man || true

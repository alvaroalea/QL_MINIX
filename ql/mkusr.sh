#!/bin/bash
# Populate DEST with the contents of the /usr file system (used by mkwin).
#   /usr/bin           every compiled command that is not in the root /bin (rootcmds.sh)
#   /usr/games         BSD games (build_games.sh), data in /usr/games/lib
#   /usr/lib           dictionary (spell), tmac/ (nroff macros), ...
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
	cp ../mgr/usr/menus/*.menu $DEST/mgr/menus/ 2>/dev/null || true
fi
# BSD games (build_games.sh): /usr/games, data files in /usr/games/lib
mkdir -p $DEST/games/lib
cp build/games/* $DEST/games/ 2>/dev/null || true
[ -d build/games.lib ] && cp -r build/games.lib/. $DEST/games/lib/
./mkdict.sh $DEST/lib/dictionary || true	# word list for spell (needs the host's /usr/share/dict)
[ -d usrlib ] && cp -r usrlib/. $DEST/lib/
# native C compiler (build_devel.sh): /usr/include, /usr/lib/{crtso.o,libc.a,c68rt.o}
[ -d build/devel ] && cp -r build/devel/. $DEST/
[ -x ./mkman.py ] && ./mkman.py $DEST/man || true

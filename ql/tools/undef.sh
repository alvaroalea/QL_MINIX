#!/bin/bash
# undef.sh GAME : list the undefined symbols when linking build/games.obj/GAME/*.o
cd "$(dirname "$0")/.."
LG=$(m68k-linux-gnu-gcc -m68000 -mshort -print-libgcc-file-name)
m68k-linux-gnu-ld -T user.ld --defsym BASE=0 -o /dev/null build/lib/crtso.o $(for d in "$@"; do echo build/games.obj/$d/*.o; done) build/games.obj/libcurses.a build/games.obj/libgames.a build/lib/libc.a $LG 2>&1 | grep -o "undefined reference to .*\|multiple definition.*" | sort | uniq -c

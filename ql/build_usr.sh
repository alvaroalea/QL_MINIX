#!/bin/bash
# Build every command that goes to /usr/bin (and /bin): single files, the shell,
# scripts and multi-file programs.  Output: build/bin/*.   Failures are listed at the end.
cd "$(dirname "$0")"
FAIL=
S=../src/commands
./build_lib.sh >/dev/null || exit 1
CMDS=$(for f in $S/*.c; do basename $f .c; done)
out=$(./build_cmds.sh $CMDS 2>&1); echo "$out" | grep -v '^ok' ; FAIL="$FAIL $(echo "$out" | grep -E 'FAIL' | awk '{print $3}')"
./build_sh.sh || FAIL="$FAIL sh"
./build_scripts.sh >/dev/null
for d in make ar m4 patch nroff indent bawk ic mined elvis de; do ./build_dir.sh $d | grep -v '^ok' && FAIL="$FAIL $d"; done
for n in ctags ref virecover; do ONLY=$n ./build_dir.sh elvis -n $n | grep -v '^ok' && FAIL="$FAIL $n"; done
# MGR window system (server, spawner, libraries, clients): see ../mgr/MGR4QL_MINIX.md
./build_mgr.sh | grep -v '^build_mgr: ok\|^build_mgr: mgrstart ok' && FAIL="$FAIL mgr"
./build_mgrlib.sh >/dev/null || FAIL="$FAIL mgrlib"
./build_mgrclients.sh | grep ' FAIL' && FAIL="$FAIL mgrclients"
# the CAD, a program for MGR that has its own project (QL_ACad): see doc/CAD.md
./build_cad.sh || FAIL="$FAIL cad"
# test programs (bad and pt are not put in the images, see rootcmds.sh)
CF="-std=gnu89 -U__STDC__ -D_POSIX_SOURCE -D_MINIX -m68000 -mshort -ffreestanding -fno-pic -fno-ivopts -fno-tree-slsr -fno-tree-scev-cprop -fno-store-merging -fno-expensive-optimizations -fno-tree-ch -mstrict-align -O2 -w -I../src/include"
LG=$(m68k-linux-gnu-gcc -m68000 -mshort -print-libgcc-file-name)
for n in bad pt cols vdutest mousetest; do tools/mcc $CF -c test/$n.c -o build/cmd/$n.o && python3 tools/mkexe.py build/bin/$n build/lib/crtso.o build/cmd/$n.o build/lib/libc.a $LG; done
echo "build_usr: done; failures:${FAIL:- none}"

# Options to compile and link MGR clients (sourced from ql/, not run): build_mgrclients.sh and tools/mgrcc.
M=../mgr/src/src
U=../mgr/usr
LG=$(m68k-linux-gnu-gcc -m68000 -mshort -print-libgcc-file-name)
CF="-std=gnu89 -D_POSIX_SOURCE -D_MINIX -DQLMINIX -DQLCLIENT -m68000 -mshort -ffreestanding -include sys/types.h -fno-pic -fno-ivopts -fno-tree-slsr -fno-tree-scev-cprop -fno-store-merging -fno-expensive-optimizations -fno-tree-ch -mstrict-align -O1 -w -nostdinc -D__FreeBSD__ -include qlcompat.h -I mgr/compat -I../src/include -I$M/libbitblit/ql -I$U/include -DHFONTDIR=\"/usr/mgr/hfont\""
LF="-std=gnu89 -U__STDC__ -D_POSIX_SOURCE -D_MINIX -m68000 -mshort -ffreestanding -fno-pic -fno-ivopts -fno-tree-slsr -fno-tree-scev-cprop -fno-store-merging -fno-expensive-optimizations -fno-tree-ch -mstrict-align -O2 -w -I../src/include"

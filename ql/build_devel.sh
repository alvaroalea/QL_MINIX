#!/bin/bash
# Build the native development system that runs inside Minix/QL:
#   as68 ld cpp c68 (build_*.sh), cc driver (devel/cc.c), /usr/include, /usr/lib/{crtso.o,libc.a,c68rt.o}
# Output: build/bin/{as68,ld,cpp,c68,cc} and build/devel/{include,lib} (copied to /usr by mkusr.sh)
# needs: make -C vasm (host as, used for the gas-syntax runtime files), build_native.sh
set -e
cd "$(dirname "$0")"
./build_as68.sh | tail -1
./build_ld.sh | tail -1
./build_cpp.sh | tail -1
./build_c68.sh | tail -1
make -s -C xtc68/as68 >/dev/null
./build_native.sh | tail -1
mkdir -p build/devel/lib build/devel/include
cp -r ../src/include/. build/devel/include/
cp build/native/crtso.o build/native/libc.a build/devel/lib/
build/host/as68 rt/as68/c68rt.s -o build/devel/lib/c68rt.o
./build_cc.sh | tail -1
ls -l build/bin/{as68,ld,cpp,c68,cc}

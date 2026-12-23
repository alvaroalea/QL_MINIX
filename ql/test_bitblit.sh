#!/bin/bash
# Host test of libbitblit/ql (model-based, with ASAN/UBSAN).   usage: test_bitblit.sh [iterations [seed]]
cd "$(dirname "$0")/../mgr/src/src/libbitblit" || exit 1
O=$(mktemp -d); trap 'rm -rf $O' EXIT
gcc -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=undefined -Wall -Wno-unused -Wno-implicit-function-declaration -Wno-int-conversion \
    -I ql -I ../../../usr/include -I../../../usr/include/mgr -DHOSTTEST -DQL_ASM \
    ql/ql_asmhost.c ql/ql.c ql/bit_blit.c ql/bit_on.c ql/bit_point.c ql/bit_line.c ql/bit_bytescr.c ql/bit_cursor.c ql/test_bitblit.c bitmap/bit_alloc.c bitmap/bit_create.c -o $O/t 2>&1 | grep -E "error|warning: (impl|pass)" | head -20
$O/t "$@"

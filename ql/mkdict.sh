#!/bin/bash
# Build the word list used by spell(1): /usr/lib/dictionary.
# Lower-case words of 2..MAXLEN letters (default 8: the full list is 590 KB and comm needs
# minutes to read it on a QL), ASCII order (the Minix sort/comm order), one per line.
# Source: the host's Debian/Ubuntu wordlist (public domain/BSD-like SCOWL data).
# usage: [MAXLEN=n] mkdict.sh OUTFILE [WORDLIST]
OUT=${1:?usage: mkdict.sh OUTFILE [WORDLIST]}
SRC=${2:-/usr/share/dict/american-english}
[ -f "$SRC" ] || { echo "mkdict: $SRC not found; spell will have no dictionary" >&2; exit 1; }
LC_ALL=C grep -E "^[a-z]{2,${MAXLEN:-8}}\$" "$SRC" | LC_ALL=C sort -u > "$OUT"

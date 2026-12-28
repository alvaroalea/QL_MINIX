#!/bin/bash
# Build the data file of fortune(1): /usr/lib/fortune.dat, a selection of the 4.3BSD fortunes.
# Format: text, each fortune followed by a line "%%" (the last one too).
# Limits: 64 KB in total (fortune.c multiplies the size by a 15 bit random number in a long)
# and lines of 63 columns (console).
# usage: mkfortune.sh OUTFILE [SOURCE]
OUT=${1:?usage: mkfortune.sh OUTFILE [SOURCE]}
SRC=${2:-$(dirname "$0")/../2.11bsd/games/fortune/scene.4.3}
[ -f "$SRC" ] || { echo "mkfortune: $SRC not found; fortune will not work" >&2; exit 1; }
expand "$SRC" | LC_ALL=C awk '
/^%%$/ {	# of those that are good, 2 of every 3, to take them from the whole file
	if (ok && c != "" && length(c) < 600 && ++k % 3 && n + length(c) + 3 < 64000) {
		printf "%s%%%%\n", c; n += length(c) + 3
	}
	c = ""; ok = 1; next
}
BEGIN { ok = 1 }
{ c = c $0 "\n"; if (length($0) > 63 || /[^ -~]/) ok = 0 }' > "$OUT"

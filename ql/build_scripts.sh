#!/bin/bash
# Install the shell-script commands (src/commands/NAME.sh) as build/bin/NAME.
# usage: build_scripts.sh [name...]   (default: every *.sh in src/commands)
cd "$(dirname "$0")"
S=../src/commands
mkdir -p build/bin
LIST="$@"
[ -n "$LIST" ] || LIST=$(for f in $S/*.sh; do basename $f .sh; done)
for n in $LIST; do
	cp $S/$n.sh build/bin/$n && chmod 755 build/bin/$n && echo "ok $n (script)"
done

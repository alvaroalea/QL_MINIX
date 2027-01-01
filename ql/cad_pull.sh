#!/bin/sh
# Bring to extras/cad (a git subtree) what is new in QL_ACad, the project where the CAD is developed.
# The first time it adds the subtree.  Same idea as tools/cad_pull.sh of QL_CPM68K.
# usage: cad_pull.sh [URL [BRANCH]]
#
# build_cad.sh runs it every time, so what is not serious (no network, changes without a commit...)
# is only a warning, and the CAD that is here is used.  Only a merge conflict is an error; the merge
# is undone.
url=${1:-https://github.com/alvaroalea/QL_ACad.git}
branch=${2:-main}
dir=extras/cad

skip() {
	echo "cad_pull: $1; $dir is not updated" >&2
	exit 0
}

cd "$(dirname "$0")/.." || exit 1
[ -e .git ] || skip "this is not a git repository"
GIT_TERMINAL_PROMPT=0 git fetch -q --no-tags "$url" "$branch" || skip "cannot read $url"
new=$(git rev-parse FETCH_HEAD) || exit 1
if git rev-parse -q --verify "HEAD:$dir" >/dev/null; then
	what=merge
	git merge-base --is-ancestor "$new" HEAD && exit 0	# nothing new
	[ "$(git rev-parse "$new^{tree}")" = "$(git rev-parse "HEAD:$dir")" ] && exit 0
else
	what=add
	[ ! -e "$dir" ] || skip "$dir exists and is not in git"
fi
[ ! -e "$(git rev-parse --git-path MERGE_HEAD)" ] || skip "there is a merge not finished"
git diff-index --quiet HEAD -- || skip "there are changes without a commit"
git subtree -h >/dev/null 2>&1
[ $? -eq 129 ] || skip "git subtree is not installed"

if ! git subtree $what -P "$dir" -m "Merge QL_ACad $(git rev-parse --short "$new") into $dir" "$new"; then
	[ ! -e "$(git rev-parse --git-path MERGE_HEAD)" ] || git merge --abort
	echo "cad_pull: git subtree $what of $url failed. To solve it by hand:" >&2
	echo "    git subtree $what -P $dir $url $branch" >&2
	echo "or, to build with the CAD that is here: CADPULL=0" >&2
	exit 1
fi

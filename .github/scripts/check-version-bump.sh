#!/bin/sh
# Checks that a pull request raises the app's version in client/version.pri
# above the version on the branch it merges into.
#   usage: check-version-bump.sh <base commit or branch>
set -eu
base="$1"
file=client/version.pri

field() { # field <name> <file contents>
	printf '%s\n' "$2" | sed -n "s/^$1 *= *\([0-9][0-9]*\) *$/\1/p"
}

old=$(git show "$base:$file" 2>/dev/null || true)
new=$(cat "$file")
if [ -z "$old" ]; then
	echo "$file is new in this pull request; nothing to compare with."
	exit 0
fi

o_maj=$(field SIGNET_VERSION_MAJOR "$old"); n_maj=$(field SIGNET_VERSION_MAJOR "$new")
o_min=$(field SIGNET_VERSION_MINOR "$old"); n_min=$(field SIGNET_VERSION_MINOR "$new")
o_pat=$(field SIGNET_VERSION_PATCH "$old"); n_pat=$(field SIGNET_VERSION_PATCH "$new")
o_date=$(field SIGNET_RELEASE_DATE "$old"); n_date=$(field SIGNET_RELEASE_DATE "$new")
for v in "$n_maj" "$n_min" "$n_pat" "$n_date"; do
	if [ -z "$v" ]; then
		echo "::error file=$file::Couldn't read the version from $file."
		exit 1
	fi
done

o=$((o_maj * 10000 + o_min * 100 + o_pat))
n=$((n_maj * 10000 + n_min * 100 + n_pat))
echo "Version on the base branch: $o_maj.$o_min.$o_pat ($o_date)"
echo "Version in this pull request: $n_maj.$n_min.$n_pat ($n_date)"

if [ "$n" -le "$o" ]; then
	echo "::error file=$file::Raise the version: set SIGNET_VERSION_MINOR to $((o_min + 1)) (and SIGNET_RELEASE_DATE to today) in $file."
	exit 1
fi
if [ "$n_date" -lt "$o_date" ]; then
	echo "::error file=$file::SIGNET_RELEASE_DATE ($n_date) is earlier than on the base branch ($o_date)."
	exit 1
fi
echo "OK"

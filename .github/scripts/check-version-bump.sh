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
o_alp=$(field SIGNET_VERSION_ALPHA "$old"); n_alp=$(field SIGNET_VERSION_ALPHA "$new")
o_date=$(field SIGNET_RELEASE_DATE "$old"); n_date=$(field SIGNET_RELEASE_DATE "$new")
for v in "$n_maj" "$n_min" "$n_pat" "$n_alp" "$n_date"; do
	if [ -z "$v" ]; then
		echo "::error file=$file::Couldn't read the version from $file."
		exit 1
	fi
done
# Versions from before the alpha numbers have no SIGNET_VERSION_ALPHA.
o_alp=${o_alp:-0}

# In an alpha, the alpha number is the third plain number: 1.0 Alpha 2 is
# 1.0.2 (see version.pri).
third() { if [ "$1" -gt 0 ]; then echo "$1"; else echo "$2"; fi; }
o_thi=$(third "$o_alp" "$o_pat"); n_thi=$(third "$n_alp" "$n_pat")
o=$((o_maj * 10000 + o_min * 100 + o_thi))
n=$((n_maj * 10000 + n_min * 100 + n_thi))

show() { # show <major> <minor> <third> <alpha>
	if [ "$4" -gt 0 ]; then echo "$1.$2 Alpha $4 ($1.$2.$3)"; else echo "$1.$2.$3"; fi
}
echo "Version on the base branch: $(show "$o_maj" "$o_min" "$o_thi" "$o_alp"), $o_date"
echo "Version in this pull request: $(show "$n_maj" "$n_min" "$n_thi" "$n_alp"), $n_date"

if [ "$n" -le "$o" ]; then
	if [ "$o_alp" -gt 0 ] && [ "$n_alp" -gt 0 ]; then
		echo "::error file=$file::Raise the version: set SIGNET_VERSION_ALPHA to $((o_alp + 1)) (and SIGNET_RELEASE_DATE to today) in $file."
	elif [ "$o_alp" -gt 0 ]; then
		echo "::error file=$file::Leaving the alpha: set SIGNET_VERSION_PATCH above $o_alp, or raise SIGNET_VERSION_MINOR, in $file."
	else
		echo "::error file=$file::Raise the version: set SIGNET_VERSION_MINOR to $((o_min + 1)) (and SIGNET_RELEASE_DATE to today) in $file."
	fi
	exit 1
fi
if [ "$n_date" -lt "$o_date" ]; then
	echo "::error file=$file::SIGNET_RELEASE_DATE ($n_date) is earlier than on the base branch ($o_date)."
	exit 1
fi
echo "OK"

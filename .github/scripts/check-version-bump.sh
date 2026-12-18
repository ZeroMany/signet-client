#!/bin/sh
# Checks that a pull request raises the app's version in client/version.pri
# above the version on the branch it merges into.
#   usage: check-version-bump.sh <base commit or branch>
#
# It compares the Android version codes, the one number that has to go up
# with every version (phones won't install a lower one): 1.0 Alpha 1 is
# 0.9.18.1, so 91801; 1.0 Beta 1 is 0.9.19.1, so 91901; 1.0.0 is 1000000;
# 0.10.0, from before the alpha, was 1000.
set -eu
base="$1"
file=client/version.pri

field() { # field <name> <file contents>
	printf '%s\n' "$2" | sed -n "s/^$1 *= *\([0-9][0-9.]*\) *$/\1/p"
}

# describe <file contents>: prints "<version code> <version as people see it>"
describe() {
	maj=$(field SIGNET_VERSION_MAJOR "$1"); min=$(field SIGNET_VERSION_MINOR "$1")
	pat=$(field SIGNET_VERSION_PATCH "$1"); alp=$(field SIGNET_VERSION_ALPHA "$1")
	bet=$(field SIGNET_VERSION_BETA "$1")
	if [ -z "$maj" ] || [ -z "$min" ] || [ -z "$pat" ]; then
		return 1
	fi
	if [ -n "$bet" ] && [ "$bet" -gt 0 ]; then
		nums=$(field SIGNET_BETA_NUMBERS "$1")
		[ -n "$nums" ] || return 1
		set -- $(echo "$nums" | tr . ' ')
		echo "$(($1 * 1000000 + $2 * 10000 + $3 * 100 + bet)) $maj.$min Beta $bet ($nums.$bet)"
	elif [ -z "$alp" ]; then
		# From before the alpha: major, minor and patch, two digits each.
		echo "$((maj * 10000 + min * 100 + pat)) $maj.$min.$pat"
	elif [ "$alp" -gt 0 ]; then
		nums=$(field SIGNET_ALPHA_NUMBERS "$1")
		[ -n "$nums" ] || return 1
		set -- $(echo "$nums" | tr . ' ')
		echo "$(($1 * 1000000 + $2 * 10000 + $3 * 100 + alp)) $maj.$min Alpha $alp ($nums.$alp)"
	else
		echo "$((maj * 1000000 + min * 10000 + pat * 100)) $maj.$min.$pat"
	fi
}

old=$(git show "$base:$file" 2>/dev/null || true)
new=$(cat "$file")
if [ -z "$old" ]; then
	echo "$file is new in this pull request; nothing to compare with."
	exit 0
fi

if ! n=$(describe "$new") || [ -z "$(field SIGNET_RELEASE_DATE "$new")" ]; then
	echo "::error file=$file::Couldn't read the version from $file."
	exit 1
fi
o=$(describe "$old") || o="0 (unreadable)"
o_code=${o%% *}; n_code=${n%% *}
o_date=$(field SIGNET_RELEASE_DATE "$old"); n_date=$(field SIGNET_RELEASE_DATE "$new")
o_alp=$(field SIGNET_VERSION_ALPHA "$old"); n_alp=$(field SIGNET_VERSION_ALPHA "$new")
o_bet=$(field SIGNET_VERSION_BETA "$old"); n_bet=$(field SIGNET_VERSION_BETA "$new")
o_min=$(field SIGNET_VERSION_MINOR "$old")
echo "Version on the base branch: ${o#* }, ${o_date:-no date} (Android version code $o_code)"
echo "Version in this pull request: ${n#* }, $n_date (Android version code $n_code)"

if [ "$n_code" -le "$o_code" ]; then
	if [ "${o_bet:-0}" -gt 0 ] && [ "${n_bet:-0}" -gt 0 ]; then
		echo "::error file=$file::Raise the version: set SIGNET_VERSION_BETA to $((o_bet + 1)) (and SIGNET_RELEASE_DATE to today) in $file."
	elif [ "${o_alp:-0}" -gt 0 ] && [ "${n_alp:-0}" -gt 0 ]; then
		echo "::error file=$file::Raise the version: set SIGNET_VERSION_ALPHA to $((o_alp + 1)) (and SIGNET_RELEASE_DATE to today) in $file."
	else
		echo "::error file=$file::Raise the version: set SIGNET_VERSION_MINOR to $((o_min + 1)) (and SIGNET_RELEASE_DATE to today) in $file."
	fi
	exit 1
fi
if [ -n "$o_date" ] && [ "$n_date" -lt "$o_date" ]; then
	echo "::error file=$file::SIGNET_RELEASE_DATE ($n_date) is earlier than on the base branch ($o_date)."
	exit 1
fi
echo "OK"

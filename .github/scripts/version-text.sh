#!/bin/sh
# Prints the app's version as client/version.pri works it out.
#   version-text.sh          the text people see: "1.0 Alpha 1" in the
#                            alpha, "1.0 Beta 1" in the beta, else "1.0.0"
#                            (the Android version name)
#   version-text.sh numbers  the plain numbers: 0.9.18.1 for 1.0 Alpha 1,
#                            0.9.19.1 for 1.0 Beta 1, else 1.0.0 (Windows
#                            file details, Mac Info.plist)
set -eu
file=client/version.pri
field() { sed -n "s/^$1 *= *\([0-9][0-9.]*\) *$/\1/p" "$file"; }
maj=$(field SIGNET_VERSION_MAJOR); min=$(field SIGNET_VERSION_MINOR)
pat=$(field SIGNET_VERSION_PATCH); alp=$(field SIGNET_VERSION_ALPHA)
bet=$(field SIGNET_VERSION_BETA)
if [ "${bet:-0}" -gt 0 ]; then
	if [ "${1:-}" = numbers ]; then
		echo "$(field SIGNET_BETA_NUMBERS).$bet"
	else
		echo "$maj.$min Beta $bet"
	fi
elif [ "${alp:-0}" -gt 0 ]; then
	if [ "${1:-}" = numbers ]; then
		echo "$(field SIGNET_ALPHA_NUMBERS).$alp"
	else
		echo "$maj.$min Alpha $alp"
	fi
else
	echo "$maj.$min.$pat"
fi

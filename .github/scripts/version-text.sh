#!/bin/sh
# Prints the app's version as client/version.pri works it out.
#   version-text.sh          the text people see: "1.0 Alpha 1" in an
#                            alpha, else "1.0.0" (the Android version name)
#   version-text.sh numbers  the plain numbers: 1.0.1 for 1.0 Alpha 1
#                            (Windows file details, Mac Info.plist)
set -eu
file=client/version.pri
field() { sed -n "s/^$1 *= *\([0-9][0-9]*\) *$/\1/p" "$file"; }
maj=$(field SIGNET_VERSION_MAJOR); min=$(field SIGNET_VERSION_MINOR)
pat=$(field SIGNET_VERSION_PATCH); alp=$(field SIGNET_VERSION_ALPHA)
alp=${alp:-0}
if [ "$alp" -gt 0 ]; then third=$alp; else third=$pat; fi
if [ "${1:-}" = numbers ]; then
	echo "$maj.$min.$third"
elif [ "$alp" -gt 0 ]; then
	echo "$maj.$min Alpha $alp"
else
	echo "$maj.$min.$pat"
fi

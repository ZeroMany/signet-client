# The app's version, for every build: Windows, Linux, Mac and Android.
# This is the only place to change it.
#
# During the 1.0 alpha, every pull request raises SIGNET_VERSION_ALPHA by
# one (1.0 Alpha 1, then 1.0 Alpha 2, ...) and sets SIGNET_RELEASE_DATE to
# the day it's made. CI checks that the version went up.
#
# "1.0 Alpha 1" is what the About dialog and Android show. Underneath, in
# the Windows file details, the Mac Info.plist and the Android version
# code, the alpha keeps the numbering of the original Signet client, whose
# last version was 0.9.17.1: 1.0 Alpha N is 0.9.18.N.
# Write numbers without leading zeros; the date is YYYYMMDD.

SIGNET_VERSION_MAJOR = 1
SIGNET_VERSION_MINOR = 0
SIGNET_VERSION_PATCH = 0
# The alpha number, from 1 to 99. Set it to 0 when 1.0 is released: the
# version is then MAJOR.MINOR.PATCH everywhere (1.0.0), which is above
# every alpha's 0.9.18.N.
SIGNET_VERSION_ALPHA = 10
SIGNET_VERSION_ALPHA = 11
SIGNET_RELEASE_DATE = 20261217

# ---- Nothing to change below this line ----

# The plain numbers of the 1.0 alpha, before the alpha number.
SIGNET_ALPHA_NUMBERS = 0.9.18

greaterThan(SIGNET_VERSION_ALPHA, 99): error("version.pri: SIGNET_VERSION_ALPHA must be 99 or less")
greaterThan(SIGNET_VERSION_ALPHA, 0) {
	!equals(SIGNET_VERSION_MAJOR, 1)|!equals(SIGNET_VERSION_MINOR, 0) {
		error("version.pri: only 1.0 has alpha numbers; set SIGNET_VERSION_ALPHA to 0")
	}
	SIGNET_VERSION_TEXT = "$${SIGNET_VERSION_MAJOR}.$${SIGNET_VERSION_MINOR} Alpha $${SIGNET_VERSION_ALPHA}"
	SIGNET_NUMBERS = $$split(SIGNET_ALPHA_NUMBERS, .) $$SIGNET_VERSION_ALPHA
} else {
	SIGNET_VERSION_TEXT = $${SIGNET_VERSION_MAJOR}.$${SIGNET_VERSION_MINOR}.$${SIGNET_VERSION_PATCH}
	SIGNET_NUMBERS = $$SIGNET_VERSION_MAJOR $$SIGNET_VERSION_MINOR $$SIGNET_VERSION_PATCH 0
}
SIGNET_NUMBER_MAJOR = $$member(SIGNET_NUMBERS, 0)
SIGNET_NUMBER_MINOR = $$member(SIGNET_NUMBERS, 1)
SIGNET_NUMBER_STEP = $$member(SIGNET_NUMBERS, 2)
SIGNET_NUMBER_SUBSTEP = $$member(SIGNET_NUMBERS, 3)

# The plain numbers, for the Windows file details and the Mac Info.plist,
# which don't allow words in a version: 0.9.18.1 in the alpha, then 1.0.0.
SIGNET_VERSION_NUMBERS = $${SIGNET_NUMBER_MAJOR}.$${SIGNET_NUMBER_MINOR}.$${SIGNET_NUMBER_STEP}
!equals(SIGNET_NUMBER_SUBSTEP, 0): SIGNET_VERSION_NUMBERS = $${SIGNET_VERSION_NUMBERS}.$${SIGNET_NUMBER_SUBSTEP}
VERSION = $$SIGNET_VERSION_NUMBERS

# For the About dialog (see SignetApplication::versionText)
DEFINES += SIGNET_VERSION_MAJOR=$$SIGNET_VERSION_MAJOR \
	SIGNET_VERSION_MINOR=$$SIGNET_VERSION_MINOR \
	SIGNET_VERSION_PATCH=$$SIGNET_VERSION_PATCH \
	SIGNET_VERSION_ALPHA=$$SIGNET_VERSION_ALPHA \
	SIGNET_NUMBER_MAJOR=$$SIGNET_NUMBER_MAJOR \
	SIGNET_NUMBER_MINOR=$$SIGNET_NUMBER_MINOR \
	SIGNET_NUMBER_STEP=$$SIGNET_NUMBER_STEP \
	SIGNET_NUMBER_SUBSTEP=$$SIGNET_NUMBER_SUBSTEP \
	SIGNET_RELEASE_DATE=$$SIGNET_RELEASE_DATE

# Android shows the same text as the About dialog ("1.0 Alpha 1"). Its
# version code is a whole number that goes up with every version, made
# from the plain numbers, two digits each: 0.9.18.1 is 91801 and 1.0.0 is
# 1000000. (Before the alpha, 0.10.0 was 1000, so phones still update.)
ANDROID_VERSION_NAME = $$SIGNET_VERSION_TEXT
ANDROID_VERSION_CODE = $$num_add($${SIGNET_NUMBER_MAJOR}$$format_number($$SIGNET_NUMBER_MINOR, width=2 zeropad)$$format_number($$SIGNET_NUMBER_STEP, width=2 zeropad)$$format_number($$SIGNET_NUMBER_SUBSTEP, width=2 zeropad), 0)

# The app's version, for every build: Windows, Linux, Mac and Android.
# This is the only place to change it.
#
# During the 1.0 beta, every pull request raises SIGNET_VERSION_BETA by
# one (1.0 Beta 1, then 1.0 Beta 2, ...) and sets SIGNET_RELEASE_DATE to
# the day it's made. CI checks that the version went up.
#
# "1.0 Beta 1" is what the About dialog and Android show. Underneath, in
# the Windows file details, the Mac Info.plist and the Android version
# code, the numbering carries on from the original Signet client, whose
# last version was 0.9.17.1: 1.0 Alpha N was 0.9.18.N, and 1.0 Beta N is
# 0.9.19.N, so every beta is above every alpha.
# Write numbers without leading zeros; the date is YYYYMMDD.

SIGNET_VERSION_MAJOR = 1
SIGNET_VERSION_MINOR = 0
SIGNET_VERSION_PATCH = 0
# The alpha number, from 1 to 99. The alpha ended with 1.0 Alpha 18, so it
# stays 0 now.
SIGNET_VERSION_ALPHA = 0
# The beta number, from 1 to 99. Set it to 0 when 1.0 is released: the
# version is then MAJOR.MINOR.PATCH everywhere (1.0.0), which is above
# every beta's 0.9.19.N.
SIGNET_VERSION_BETA = 10
SIGNET_RELEASE_DATE = 20261230

# ---- Nothing to change below this line ----

# The plain numbers of the 1.0 alpha and beta, before the alpha or beta
# number.
SIGNET_ALPHA_NUMBERS = 0.9.18
SIGNET_BETA_NUMBERS = 0.9.19

isEmpty(SIGNET_VERSION_BETA): SIGNET_VERSION_BETA = 0
greaterThan(SIGNET_VERSION_ALPHA, 99): error("version.pri: SIGNET_VERSION_ALPHA must be 99 or less")
greaterThan(SIGNET_VERSION_BETA, 99): error("version.pri: SIGNET_VERSION_BETA must be 99 or less")
greaterThan(SIGNET_VERSION_ALPHA, 0):greaterThan(SIGNET_VERSION_BETA, 0) {
	error("version.pri: set either SIGNET_VERSION_ALPHA or SIGNET_VERSION_BETA, not both")
}
greaterThan(SIGNET_VERSION_ALPHA, 0)|greaterThan(SIGNET_VERSION_BETA, 0) {
	!equals(SIGNET_VERSION_MAJOR, 1)|!equals(SIGNET_VERSION_MINOR, 0) {
		error("version.pri: only 1.0 has alpha and beta numbers; set SIGNET_VERSION_ALPHA and SIGNET_VERSION_BETA to 0")
	}
}
greaterThan(SIGNET_VERSION_ALPHA, 0) {
	SIGNET_VERSION_TEXT = "$${SIGNET_VERSION_MAJOR}.$${SIGNET_VERSION_MINOR} Alpha $${SIGNET_VERSION_ALPHA}"
	SIGNET_NUMBERS = $$split(SIGNET_ALPHA_NUMBERS, .) $$SIGNET_VERSION_ALPHA
} else:greaterThan(SIGNET_VERSION_BETA, 0) {
	SIGNET_VERSION_TEXT = "$${SIGNET_VERSION_MAJOR}.$${SIGNET_VERSION_MINOR} Beta $${SIGNET_VERSION_BETA}"
	SIGNET_NUMBERS = $$split(SIGNET_BETA_NUMBERS, .) $$SIGNET_VERSION_BETA
} else {
	SIGNET_VERSION_TEXT = $${SIGNET_VERSION_MAJOR}.$${SIGNET_VERSION_MINOR}.$${SIGNET_VERSION_PATCH}
	SIGNET_NUMBERS = $$SIGNET_VERSION_MAJOR $$SIGNET_VERSION_MINOR $$SIGNET_VERSION_PATCH 0
}
SIGNET_NUMBER_MAJOR = $$member(SIGNET_NUMBERS, 0)
SIGNET_NUMBER_MINOR = $$member(SIGNET_NUMBERS, 1)
SIGNET_NUMBER_STEP = $$member(SIGNET_NUMBERS, 2)
SIGNET_NUMBER_SUBSTEP = $$member(SIGNET_NUMBERS, 3)

# The plain numbers, for the Windows file details and the Mac Info.plist,
# which don't allow words in a version: 0.9.19.1 for 1.0 Beta 1, then 1.0.0.
SIGNET_VERSION_NUMBERS = $${SIGNET_NUMBER_MAJOR}.$${SIGNET_NUMBER_MINOR}.$${SIGNET_NUMBER_STEP}
!equals(SIGNET_NUMBER_SUBSTEP, 0): SIGNET_VERSION_NUMBERS = $${SIGNET_VERSION_NUMBERS}.$${SIGNET_NUMBER_SUBSTEP}
VERSION = $$SIGNET_VERSION_NUMBERS

# For the About dialog (see SignetApplication::versionText)
DEFINES += SIGNET_VERSION_MAJOR=$$SIGNET_VERSION_MAJOR \
	SIGNET_VERSION_MINOR=$$SIGNET_VERSION_MINOR \
	SIGNET_VERSION_PATCH=$$SIGNET_VERSION_PATCH \
	SIGNET_VERSION_ALPHA=$$SIGNET_VERSION_ALPHA \
	SIGNET_VERSION_BETA=$$SIGNET_VERSION_BETA \
	SIGNET_NUMBER_MAJOR=$$SIGNET_NUMBER_MAJOR \
	SIGNET_NUMBER_MINOR=$$SIGNET_NUMBER_MINOR \
	SIGNET_NUMBER_STEP=$$SIGNET_NUMBER_STEP \
	SIGNET_NUMBER_SUBSTEP=$$SIGNET_NUMBER_SUBSTEP \
	SIGNET_RELEASE_DATE=$$SIGNET_RELEASE_DATE

# Android shows the same text as the About dialog ("1.0 Beta 1"). Its
# version code is a whole number that goes up with every version, made
# from the plain numbers, two digits each: 0.9.18.1 (1.0 Alpha 1) is
# 91801, 0.9.19.1 (1.0 Beta 1) is 91901 and 1.0.0 is 1000000. (Before
# the alpha, 0.10.0 was 1000, so phones still update.)
ANDROID_VERSION_NAME = $$SIGNET_VERSION_TEXT
ANDROID_VERSION_CODE = $$num_add($${SIGNET_NUMBER_MAJOR}$$format_number($$SIGNET_NUMBER_MINOR, width=2 zeropad)$$format_number($$SIGNET_NUMBER_STEP, width=2 zeropad)$$format_number($$SIGNET_NUMBER_SUBSTEP, width=2 zeropad), 0)

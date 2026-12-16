# The app's version, for every build: Windows, Linux, Mac and Android.
# This is the only place to change it.
#
# During the 1.0 alpha, every pull request raises SIGNET_VERSION_ALPHA by
# one (1.0 Alpha 1, then 1.0 Alpha 2, ...) and sets SIGNET_RELEASE_DATE to
# the day it's made. CI checks that the version went up.
# Write numbers without leading zeros; the date is YYYYMMDD.

SIGNET_VERSION_MAJOR = 1
SIGNET_VERSION_MINOR = 0
# The alpha number, from 1 to 99. Set it to 0 for a release that isn't an
# alpha; SIGNET_VERSION_PATCH is used instead then, and has to be higher
# than the last alpha number (or raise SIGNET_VERSION_MINOR).
SIGNET_VERSION_ALPHA = 1
SIGNET_VERSION_PATCH = 0
SIGNET_RELEASE_DATE = 20261216

# ---- Nothing to change below this line ----

greaterThan(SIGNET_VERSION_ALPHA, 99): error("version.pri: SIGNET_VERSION_ALPHA must be 99 or less")
greaterThan(SIGNET_VERSION_ALPHA, 0) {
	# "1.0 Alpha 1"; underneath it is 1.0.1.
	SIGNET_VERSION_THIRD = $$SIGNET_VERSION_ALPHA
	SIGNET_VERSION_TEXT = "$${SIGNET_VERSION_MAJOR}.$${SIGNET_VERSION_MINOR} Alpha $${SIGNET_VERSION_ALPHA}"
} else {
	SIGNET_VERSION_THIRD = $$SIGNET_VERSION_PATCH
	SIGNET_VERSION_TEXT = $${SIGNET_VERSION_MAJOR}.$${SIGNET_VERSION_MINOR}.$${SIGNET_VERSION_PATCH}
}

# Plain numbers, for the Windows file details and the Mac Info.plist,
# which don't allow words in a version.
VERSION = $${SIGNET_VERSION_MAJOR}.$${SIGNET_VERSION_MINOR}.$${SIGNET_VERSION_THIRD}

# For the About dialog (see SignetApplication::versionText)
DEFINES += SIGNET_VERSION_MAJOR=$$SIGNET_VERSION_MAJOR \
	SIGNET_VERSION_MINOR=$$SIGNET_VERSION_MINOR \
	SIGNET_VERSION_PATCH=$$SIGNET_VERSION_THIRD \
	SIGNET_VERSION_ALPHA=$$SIGNET_VERSION_ALPHA \
	SIGNET_RELEASE_DATE=$$SIGNET_RELEASE_DATE

# Android shows the same text as the About dialog ("1.0 Alpha 1"). Its
# version code is a whole number that goes up with every version, made
# from the plain numbers: 1.0.1 is 10001, 1.2.3 is 10203.
ANDROID_VERSION_NAME = $$SIGNET_VERSION_TEXT
ANDROID_VERSION_CODE = $$num_add($${SIGNET_VERSION_MAJOR}$$format_number($$SIGNET_VERSION_MINOR, width=2 zeropad)$$format_number($$SIGNET_VERSION_THIRD, width=2 zeropad), 0)

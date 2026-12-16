# The app's version, for every build: Windows, Linux, Mac and Android.
# This is the only place to change it.
#
# Every pull request raises SIGNET_VERSION_MINOR by one and sets
# SIGNET_RELEASE_DATE to the day it's made (CI checks the version).
# Write numbers without leading zeros; the date is YYYYMMDD.

SIGNET_VERSION_MAJOR = 0
SIGNET_VERSION_MINOR = 10
SIGNET_VERSION_PATCH = 0
SIGNET_RELEASE_DATE = 20261215

# ---- Nothing to change below this line ----

VERSION = $${SIGNET_VERSION_MAJOR}.$${SIGNET_VERSION_MINOR}.$${SIGNET_VERSION_PATCH}

# For the About dialog (see SignetApplication::getClientVersion)
DEFINES += SIGNET_VERSION_MAJOR=$$SIGNET_VERSION_MAJOR \
	SIGNET_VERSION_MINOR=$$SIGNET_VERSION_MINOR \
	SIGNET_VERSION_PATCH=$$SIGNET_VERSION_PATCH \
	SIGNET_RELEASE_DATE=$$SIGNET_RELEASE_DATE

# Android needs a whole number that goes up with every version:
# 0.10.0 is 1000, 0.11.0 is 1100, 1.2.3 is 10203.
ANDROID_VERSION_NAME = $$VERSION
ANDROID_VERSION_CODE = $$num_add($${SIGNET_VERSION_MAJOR}$$format_number($$SIGNET_VERSION_MINOR, width=2 zeropad)$$format_number($$SIGNET_VERSION_PATCH, width=2 zeropad), 0)

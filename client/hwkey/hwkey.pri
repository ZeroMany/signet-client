# YubiKey support. Shared by the app (desktop and Android) and its tests.
# loginkey.cpp itself is listed in client.pro and the tests' .pro file.

SOURCES += $$PWD/yubikey.cpp \
        $$PWD/yubikeyhid.cpp \
        $$PWD/yubikeyhid_platform.cpp \
        $$PWD/yubikeyapdu.cpp \
        $$PWD/loginkeybuilder.cpp \
        $$PWD/rekey.cpp \
        $$PWD/passwordstrength.cpp

HEADERS += $$PWD/loginkey.h \
        $$PWD/yubikey.h \
        $$PWD/yubikeyhid.h \
        $$PWD/yubikeyapdu.h \
        $$PWD/loginkeybuilder.h \
        $$PWD/rekey.h \
        $$PWD/passwordstrength.h

android {
# Phones: NFC (and USB through a hub) via Android's Java APIs. No PC/SC,
# and no libgcrypt, so Qt's HMAC and random source are used instead
# (they give the same bytes; see loginkey.cpp).
SOURCES += $$PWD/yubikey_android.cpp
DEFINES += HWKEY_QT_CRYPTO
} else {
# PC/SC, the smart-card service the app uses to reach the YubiKey. It is
# part of Windows and macOS. On Linux it is pcsc-lite (package
# libpcsclite-dev to build, pcscd to run).
# The keyboard interface uses the system's HID library.
win32 {
LIBS += -lwinscard -lhid -lsetupapi
}
macx {
LIBS += -framework PCSC -framework IOKit -framework CoreFoundation
}
linux {
CONFIG += link_pkgconfig
PKGCONFIG += libpcsclite
}
}

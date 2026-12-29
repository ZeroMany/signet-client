# Tests for the YubiKey unlock feature. They use a pretend YubiKey and a
# pretend Signet (a copy of how the device wraps its vault key), so they
# run anywhere, with no hardware and no network.
#
# Build and run:  qmake && make && ./hwkey_tests   (Windows: release\hwkey_tests.exe)
#
# "qmake CONFIG+=qt_crypto" builds them with Qt's HMAC instead of
# libgcrypt's, as the Android app does. The known-answer test then proves
# both give the same login keys.

# Deliberately no "network" and no "gui": this proves the feature can't
# reach the network.
QT = core testlib
CONFIG += console testcase
CONFIG -= app_bundle
TARGET = hwkey_tests
TEMPLATE = app
# Qt 6 needs C++17.
CONFIG += c++17

CLIENT = $$PWD/../..

SOURCES += tst_hwkey.cpp \
        $$CLIENT/hwkey/loginkey.cpp \
        $$CLIENT/desktop/unlockmemory.cpp \
        $$CLIENT/desktop/backupseal.cpp \
        $$CLIENT/../mlkem-native/signet_mlkem1024.c \
        $$CLIENT/../scrypt/crypto_scrypt.c \
        $$CLIENT/../scrypt/insecure_memzero.c \
        $$CLIENT/../scrypt/sha256.c \
        $$CLIENT/../scrypt/warnp.c \
        $$CLIENT/../scrypt/crypto_scrypt_smix.c

include($$CLIENT/hwkey/hwkey.pri)

qt_crypto {
DEFINES += HWKEY_QT_CRYPTO
}

INCLUDEPATH += $$CLIENT $$CLIENT/../scrypt $$CLIENT/../mlkem-native
QMAKE_CFLAGS += -std=gnu99

macx {
BREW_PREFIX = $$system(brew --prefix 2>/dev/null)
isEmpty(BREW_PREFIX): BREW_PREFIX = /opt/homebrew
LIBS += -L$$BREW_PREFIX/lib
INCLUDEPATH += $$BREW_PREFIX/include
}
win32 {
QMAKE_LFLAGS += -static
# MSYS2's static Qt 6 doesn't name every library it needs.
greaterThan(QT_MAJOR_VERSION, 5) {
QMAKE_LIBS += -lpcre2-8 -lz -lws2_32 -lole32 -lwinmm -lshlwapi -luuid -lrpcrt4 \
	-lbcrypt -lcrypt32 -luserenv -ldnsapi -liphlpapi
}
}
LIBS += -lgcrypt -lgpg-error

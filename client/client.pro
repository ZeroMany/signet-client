#-------------------------------------------------
#
# Project created by QtCreator 2016-07-17T05:31:40
#
#-------------------------------------------------

# "network" is only used for local communication between running copies
# of the app (QtSingleApplication). This app never connects to the internet.
QT       += core gui widgets network concurrent svg

# Android talks to Java (USB, NFC, the clipboard) with QJniObject, which
# is part of Qt 6's core.
android {
QT += quick
}

# Every app (Windows, Linux, Mac and Android) is built with Qt 6.
lessThan(QT_MAJOR_VERSION, 6) {
error("Signet needs Qt 6. See HOW-TO-BUILD.md.")
}

TARGET = signet
TEMPLATE = app

include(version.pri)
QMAKE_CFLAGS += -std=c99
# The signet-base C code relies on "common" global variables, which newer
# compilers (GCC 10+) reject by default.
QMAKE_CFLAGS += -fcommon
QMAKE_CXXFLAGS += -DQTCSV_STATIC_LIB
# Qt 6 needs C++17.
CONFIG += c++17
DISTFILES += client.astylerc

# The faster SSE code only exists on Intel/AMD processors, not on
# Apple M-chip (ARM) Macs.
macx|linux-g++|win32 {
contains(QT_ARCH, x86_64): CONFIG += use_sse
}

use_sse {
QMAKE_CFLAGS += -msse4.1 -DUSE_SSE
QMAKE_CXXFLAGS += -msse4.1 -DUSE_SSE
}

# GITVERSION:
# Add a git version description to the "About" dialog if
# we are in a git repository
#system(touch $$PWD/gitversion.h)
#gitver.commands = bash $$PWD/gitversion.sh
#gitver.depends = FORCE
#about.o.depends += gitver
### This will remove any DEFINES from the client/gitversion.h file
### when the distclean target is called
#gitver_cleanup.commands = echo -n '' > $$PWD/gitversion.h
#distclean.depends += gitver_cleanup
#QMAKE_EXTRA_TARGETS += gitver gitver_cleanup distclean about.o

macx {
ICON = images/signet.icns
LIBS += -framework CoreFoundation -framework IOKit
# Libraries come from Homebrew, which lives in /opt/homebrew on
# Apple M-chip Macs.
BREW_PREFIX = $$system(brew --prefix 2>/dev/null)
isEmpty(BREW_PREFIX): BREW_PREFIX = /opt/homebrew
LIBS += -L$$BREW_PREFIX/lib -lgcrypt -lgpg-error -lz
INCLUDEPATH += $$BREW_PREFIX/include
# Info.plist gets the plain version numbers from version.pri, like
# 0.9.18.1: qmake's own @FULL_VERSION@ would drop the fourth number.
signet_plist.input = $$PWD/macos/Info.plist.in
signet_plist.output = $$OUT_PWD/signet-Info.plist
QMAKE_SUBSTITUTES += signet_plist
QMAKE_INFO_PLIST = $$OUT_PWD/signet-Info.plist
}

linux-g++ | linux-g++-32 | linux-g++-64 {
	CONFIG+=gnu_linux
}

gnu_linux {
	linux_static_deps {
		LIBS += -l:libgcrypt.a -l:libgpg-error.a -l:libz.a -lX11
	} else {
		LIBS += -lgcrypt -lgpg-error -lz -lX11
	}
}

win32 {
QMAKE_LFLAGS = -static
LIBS += -lhid -lsetupapi -lz -lgcrypt -lgpg-error
# MSYS2's static Qt 6 doesn't name every library it needs (fonts, text
# shaping, images, Windows networking), so they're listed here, after Qt.
greaterThan(QT_MAJOR_VERSION, 5) {
QMAKE_LIBS += -Wl,--start-group -lharfbuzz -lfreetype -lgraphite2 -lpng16 -lbz2 \
	-lbrotlidec -lbrotlicommon -lz -lglib-2.0 -lintl -liconv -lpcre2-8 -Wl,--end-group \
	-ldnsapi -liphlpapi -lws2_32 -lole32 -lwinmm -lshlwapi -luuid -lusp10 -lrpcrt4 \
	-lbcrypt -lcrypt32 -luserenv
}
}

#
# Signetdev sources
#

# signetdev_noemulate.c replaces signet-base's signetdev_emulate.c, so the
# app can only read passwords from a real Signet device.
SOURCES += ../signet-base/signetdev/host/signetdev.c \
    signetdev_noemulate.c


macx|gnu_linux {
HEADERS += import/passimporter.h \
    import/passimportunlockdialog.h
SOURCES += import/passimporter.cpp \
    import/passimportunlockdialog.cpp
}

win32 {
SOURCES += ../signet-base/signetdev/host/rawhid/hid_WINDOWS.c \
        ../signet-base/signetdev/host/signetdev_win32.c
}

macx {
SOURCES += ../signet-base/signetdev/host/signetdev_osx.c
}

gnu_linux {
SOURCES += ../signet-base/signetdev/host/signetdev_linux.c
}

# Android has its own USB code, which replaces signet-base's outdated
# Android and Unix files.
android {
SOURCES += android/signetdev_android.c \
        android/jni/signetactivity.cpp
HEADERS += android/signetdev_android.h
}

unix:!android {
SOURCES += ../signet-base/signetdev/host/signetdev_unix.c
SOURCES += ../signet-base/signetdev/host/signetdev_unix.h
SOURCES += desktop/unixsignalwatcher.cpp
HEADERS += desktop/unixsignalwatcher.h
}

#
# ESDB data sources
#
SOURCES += esdb/esdb.cpp \
    esdb/esdbtypemodule.cpp \
    esdb/account/account.cpp \
    esdb/account/esdbaccountmodule.cpp \
    esdb/bookmark/bookmark.cpp \
    esdb/bookmark/esdbbookmarkmodule.cpp \
    esdb/generic/generic.cpp \
    esdb/generic/generictypedesc.cpp \
    esdb/generic/esdbgenericmodule.cpp \
    esdb/generic/genericfields.cpp \
    esdb/generictype/esdbgenerictypemodule.cpp

HEADERS += esdb/esdb.h \
    esdb/esdbtypemodule.h \
    esdb/account/account.h \
    esdb/account/esdbaccountmodule.h \
    esdb/bookmark/bookmark.h \
    esdb/bookmark/esdbbookmarkmodule.h \
    esdb/generic/generic.h \
    esdb/generic/genericfields.h \
    esdb/generic/generictypedesc.h \
    esdb/generic/esdbgenericmodule.h \
    esdb/generictype/esdbgenerictypemodule.h

win32|gnu_linux|macx {

#
# ESDB GUI sources
#
SOURCES += esdb-gui/esdbmodel.cpp \
    esdb-gui/databasefield.cpp \
    esdb-gui/passwordedit.cpp \
    esdb-gui/esdbactionbar.cpp \
    esdb-gui/linefieldedit.cpp \
    esdb-gui/integerfieldedit.cpp \
    esdb-gui/textblockfieldedit.cpp \
    esdb-gui/generictext.cpp \
    esdb-gui/emphasistext.cpp \
    esdb-gui/emphasislargetext.cpp \
    esdb-gui/errortext.cpp \
    esdb-gui/notetext.cpp \
    esdb-gui/processingtext.cpp \
    esdb-gui/genericfieldedit.cpp \
    esdb-gui/genericfieldeditfactory.cpp \
    esdb-gui/genericfieldseditor.cpp \
    esdb-gui/typedescedit.cpp \
    esdb-gui/groupdatabasefield.cpp \
    esdb-gui/account/editaccount.cpp \
    esdb-gui/entryform.cpp \
    esdb-gui/account/accountactionbar.cpp \
    esdb-gui/bookmark/bookmarkactionbar.cpp \
    esdb-gui/generic/genericactionbar.cpp \
    esdb-gui/generictype/generictypeactionbar.cpp \
    esdb-gui/editentrydialog.cpp \
    esdb-gui/generic/editgeneric.cpp \
    esdb-gui/bookmark/editbookmark.cpp \
    esdb-gui/generictype/editgenerictype.cpp 

HEADERS +=  esdb-gui/esdbmodel.h \
    esdb-gui/databasefield.h \
    esdb-gui/passwordedit.h \
    esdb-gui/esdbactionbar.h \
    esdb-gui/linefieldedit.h \
    esdb-gui/integerfieldedit.h \
    esdb-gui/textblockfieldedit.h \
    esdb-gui/generictext.h \
    esdb-gui/emphasistext.h \
    esdb-gui/emphasislargetext.h \
    esdb-gui/errortext.h \
    esdb-gui/notetext.h \
    esdb-gui/processingtext.h \
    esdb-gui/genericfieldedit.h \
    esdb-gui/genericfieldeditfactory.h \
    esdb-gui/genericfieldseditor.h \
    esdb-gui/typedescedit.h \
    esdb-gui/groupdatabasefield.h \
    esdb-gui/account/editaccount.h \
    esdb-gui/entryform.h \
    esdb-gui/account/accountactionbar.h \
    esdb-gui/bookmark/bookmarkactionbar.h \
    esdb-gui/generic/genericactionbar.h \
    esdb-gui/generictype/generictypeactionbar.h \
    esdb-gui/editentrydialog.h \
    esdb-gui/generic/editgeneric.h \
    esdb-gui/bookmark/editbookmark.h \
    esdb-gui/generictype/editgenerictype.h 
}

#
# Common Misc
#

SOURCES += signetapplication.cpp \
        hwkey/loginkey.cpp \
        keygeneratorthread.cpp

HEADERS  += signetapplication.h \
        keygeneratorthread.h


#
#SCrypt
#
SOURCES += ../scrypt/crypto_scrypt.c \
    ../scrypt/insecure_memzero.c \
    ../scrypt/sha256.c \
    ../scrypt/warnp.c \
    ../scrypt/crypto_scrypt_smix.c

HEADERS += ../scrypt/crypto_scrypt_smix.h \
    ../scrypt/crypto_scrypt.h \
    ../scrypt/insecure_memzero.h \
    ../scrypt/sha256.h \
    ../scrypt/warnp.h



use_sse {
    SOURCES += ../scrypt/crypto_scrypt_smix_sse2.c
    HEADERS += ../scrypt/crypto_scrypt_smix_sse2.h
}

gnu_linux|macx|win32 {


INCLUDEPATH += desktop minizip ../mlkem-native

#
# Minizip sources
#
SOURCES += minizip/unzip.c \
	minizip/zip.c \
	minizip/ioapi.c \
	minizip/mztools.c

#
# QtCSV (the CSV import; desktop only, Qt 6)
#
SOURCES += ../qtcsv/sources/contentiterator.cpp \
    ../qtcsv/sources/reader.cpp \
    ../qtcsv/sources/stringdata.cpp \
    ../qtcsv/sources/variantdata.cpp

HEADERS += ../qtcsv/sources/contentiterator.h \
    ../qtcsv/sources/filechecker.h \
    ../qtcsv/sources/symbols.h

#
# Importer sources
#
SOURCES += import/entryrenamedialog.cpp \
    import/keepassunlockdialog.cpp \
    import/databaseimporter.cpp \
    import/databaseimportcontroller.cpp \
    import/keepassimporter.cpp \
    import/csvimporter.cpp \
    import/csvimportconfigure.cpp

HEADERS += import/keepassunlockdialog.h \
    import/databaseimporter.h \
    import/databaseimportcontroller.h \
    import/keepassimporter.h \
    import/entryrenamedialog.h \
    import/csvimporter.h \
    import/csvimportconfigure.h



#
# Desktop applicaiton sources
#
SOURCES += desktop/main.cpp \
        desktop/mainwindow.cpp \
        desktop/systemtray.cpp \
        desktop/keyboardlayouttester.cpp \
        desktop/about.cpp \
        desktop/resetdevice.cpp \
        desktop/loggedinwidget.cpp \
        desktop/entryiconprovider.cpp \
        desktop/appdirs.cpp \
        desktop/unlockmemory.cpp \
        desktop/backupseal.cpp \
        ../mlkem-native/signet_mlkem1024.c \
        desktop/sealbackups.cpp \
        desktop/safeactions.cpp \
        desktop/systemlockwatcher.cpp \
        desktop/aspectratiopixmaplabel.cpp \
        desktop/changemasterpassword.cpp \
        desktop/buttonwaitdialog.cpp \
        desktop/buttonwaitwidget.cpp \
        desktop/loginwindow.cpp \
        desktop/touchprompt.cpp \
        desktop/hardwarekeydialog.cpp \
        desktop/challengerefresh.cpp \
	desktop/cleartextpasswordeditor.cpp \
	desktop/cleartextpasswordselector.cpp \
	desktop/theme.cpp \
	desktop/messageboxstyle.cpp \
	desktop/themebutton.cpp \
	desktop/sidebar.cpp \
	desktop/entrylist.cpp \
	desktop/strengthindicator.cpp \
	desktop/searchfield.cpp \
	desktop/toastcard.cpp \
	desktop/unlockpage.cpp \
	desktop/devicepage.cpp \
	desktop/deviceconfirm.cpp \
	desktop/pagewidgets.cpp \
	desktop/paneldialog.cpp \
	desktop/settingspage.cpp


HEADERS +=  desktop/mainwindow.h \
        desktop/localsettings.h \
        desktop/keyboardlayouttester.h \
        desktop/about.h \
        desktop/systemtray.h \
        desktop/resetdevice.h \
        desktop/loggedinwidget.h \
        desktop/entryiconprovider.h \
        desktop/appdirs.h \
        desktop/unlockmemory.h \
        desktop/backupseal.h \
        desktop/sealbackups.h \
        desktop/safeactions.h \
        desktop/systemlockwatcher.h \
        desktop/aspectratiopixmaplabel.h \
        desktop/changemasterpassword.h \
        desktop/buttonwaitdialog.h \
        desktop/buttonwaitwidget.h \
        desktop/loginwindow.h \
        desktop/touchprompt.h \
        desktop/hardwarekeydialog.h \
        desktop/challengerefresh.h \
	desktop/cleartextpasswordeditor.h \
	desktop/cleartextpasswordselector.h \
	desktop/theme.h \
	desktop/messageboxstyle.h \
	desktop/themebutton.h \
	desktop/sidebar.h \
	desktop/entrylist.h \
	desktop/strengthindicator.h \
	desktop/searchfield.h \
	desktop/toastcard.h \
	desktop/unlockpage.h \
	desktop/devicepage.h \
	desktop/deviceconfirm.h \
	desktop/pagewidgets.h \
	desktop/paneldialog.h \
	desktop/settingspage.h

#
# Qt single appliction
#
SOURCES += qtsingleapplication/src/qtlocalpeer.cpp \
        qtsingleapplication/src/qtsinglecoreapplication.cpp \
        qtsingleapplication/src/qtsingleapplication.cpp \
        qtsingleapplication/src/qtlockedfile.cpp

HEADERS +=  qtsingleapplication/src/qtlocalpeer.h \
    qtsingleapplication/src/QtLockedFile \
    qtsingleapplication/src/qtsinglecoreapplication.h \
    qtsingleapplication/src/QtSingleApplication \
    qtsingleapplication/src/qtsingleapplication.h \
    qtsingleapplication/src/qtlockedfile.h

win32 {
SOURCES += qtsingleapplication/src/qtlockedfile_win.cpp
}

# Locking the Signet when the computer locks or sleeps
# (desktop/systemlockwatcher.h).
win32 {
LIBS += -lwtsapi32
}
macx {
OBJECTIVE_SOURCES += desktop/systemlockwatcher_mac.mm
LIBS += -framework AppKit -framework Foundation
}
gnu_linux {
QT += dbus
}

macx:gnu_linux {
SOURCES += qtsingleapplication/src/qtlockedfile_unix.cpp
}

#
# KeepassX
#
SOURCES += ../keepassx/src/keys/CompositeKey.cpp \
    ../keepassx/src/keys/PasswordKey.cpp \
    ../keepassx/src/keys/FileKey.cpp \
    ../keepassx/src/core/AutoTypeAssociations.cpp \
    ../keepassx/src/core/Config.cpp \
    ../keepassx/src/core/Database.cpp \
    ../keepassx/src/core/DatabaseIcons.cpp \
    ../keepassx/src/core/Endian.cpp \
    ../keepassx/src/core/Entry.cpp \
    ../keepassx/src/core/EntryAttachments.cpp \
    ../keepassx/src/core/EntryAttributes.cpp \
    ../keepassx/src/core/FilePath.cpp \
    ../keepassx/src/core/Group.cpp \
    ../keepassx/src/core/InactivityTimer.cpp \
    ../keepassx/src/core/Metadata.cpp \
    ../keepassx/src/core/SignalMultiplexer.cpp \
    ../keepassx/src/core/TimeDelta.cpp \
    ../keepassx/src/core/TimeInfo.cpp \
    ../keepassx/src/core/Tools.cpp \
    ../keepassx/src/core/Uuid.cpp \
    ../keepassx/src/crypto/Crypto.cpp \
    ../keepassx/src/crypto/CryptoHash.cpp \
    ../keepassx/src/crypto/Random.cpp \
    ../keepassx/src/crypto/SymmetricCipher.cpp \
    ../keepassx/src/crypto/SymmetricCipherGcrypt.cpp \
    ../keepassx/src/format/KeePass2Reader.cpp \
    ../keepassx/src/streams/HashedBlockStream.cpp \
    ../keepassx/src/streams/LayeredStream.cpp \
    ../keepassx/src/streams/qtiocompressor.cpp \
    ../keepassx/src/streams/StoreDataStream.cpp \
    ../keepassx/src/streams/SymmetricCipherStream.cpp \
    ../keepassx/src/format/KeePass2RandomStream.cpp \
    ../keepassx/src/format/KeePass2Writer.cpp \
    ../keepassx/src/format/KeePass2XmlReader.cpp \
    ../keepassx/src/format/KeePass2XmlWriter.cpp

HEADERS += ../keepassx/src/core/AutoTypeAssociations.h \
    ../keepassx/src/core/Config.h \
    ../keepassx/src/core/Database.h \
    ../keepassx/src/core/DatabaseIcons.h \
    ../keepassx/src/core/Endian.h \
    ../keepassx/src/core/Entry.h \
    ../keepassx/src/core/EntryAttachments.h \
    ../keepassx/src/core/EntryAttributes.h \
    ../keepassx/src/core/Exporter.h \
    ../keepassx/src/core/FilePath.h \
    ../keepassx/src/core/Global.h \
    ../keepassx/src/core/Group.h \
    ../keepassx/src/core/InactivityTimer.h \
    ../keepassx/src/core/ListDeleter.h \
    ../keepassx/src/core/Metadata.h \
    ../keepassx/src/core/SignalMultiplexer.h \
    ../keepassx/src/core/TimeDelta.h \
    ../keepassx/src/core/TimeInfo.h \
    ../keepassx/src/core/Tools.h \
    ../keepassx/src/core/Uuid.h \
    ../keepassx/src/crypto/Crypto.h \
    ../keepassx/src/crypto/CryptoHash.h \
    ../keepassx/src/crypto/Random.h \
    ../keepassx/src/crypto/SymmetricCipher.h \
    ../keepassx/src/crypto/SymmetricCipherBackend.h \
    ../keepassx/src/crypto/SymmetricCipherGcrypt.h \
    ../keepassx/src/format/KeePass2.h \
    ../keepassx/src/format/KeePass2Reader.h \
    ../keepassx/src/streams/HashedBlockStream.h \
    ../keepassx/src/streams/LayeredStream.h \
    ../keepassx/src/streams/qtiocompressor.h \
    ../keepassx/src/streams/StoreDataStream.h \
    ../keepassx/src/streams/SymmetricCipherStream.h \
    ../keepassx/src/format/KeePass1.h \
    ../keepassx/src/format/KeePass2RandomStream.h \
    ../keepassx/src/format/KeePass2Writer.h \
    ../keepassx/src/format/KeePass2XmlReader.h \
    ../keepassx/src/format/KeePass2XmlWriter.h \
    ../keepassx/src/keys/CompositeKey_p.h \
    ../keepassx/src/keys/CompositeKey.h \
    ../keepassx/src/keys/FileKey.h \
    ../keepassx/src/keys/Key.h \
    ../keepassx/src/keys/PasswordKey.h

win32 {
# qmake writes the Windows resource file, with the icon and the version
# from version.pri (shown in the file's Properties > Details).
RC_ICONS = images/signet.ico
QMAKE_TARGET_PRODUCT = Signet
# The file details only take plain numbers as a version, so the
# description carries the full one, like "Signet client 1.0 Beta 1".
QMAKE_TARGET_DESCRIPTION = Signet client $$SIGNET_VERSION_TEXT
}

include(hwkey/hwkey.pri)

}

#
# Include path
#
INCLUDEPATH+=../qtcsv/include \
        ../qtcsv \
        ../scrypt \
        qtsingleapplication/src \
        ../keepassx/src \
        ../src \
        ../signet-base \
        esdb \
        esdb/account \
        esdb/bookmark \
        esdb/generic \
        esdb-gui/ \
        esdb-gui/account \
        esdb-gui/bookmark \
        esdb-gui/generic

# The phone app has its own small screens (android/qml.qrc) and doesn't
# show entry icons.
!android {
RESOURCES = resources.qrc icons/icons.qrc
}

DISTFILES += signet.rc \
    images/signet.iconset/icon_128x128.png \
    images/signet.iconset/icon_16x16.png \
    images/signet.iconset/icon_256x256.png \
    images/signet.iconset/icon_32x32.png \
    images/signet.iconset/icon_512x512.png \
    images/signet.iconset/icon_64x64.png \
    images/chase_bank.png \
    images/clipboard.svg \
    images/signet.ico \
    images/button_press.xcf \
    images/keyboard.xcf \
    images/signet.xcf \
    images/vault.xcf \
    images/vault_open.xcf

android {
# The phone app is read-only: unlock, find an account, copy its username or
# password. Changes to the vault are made on a computer. Its screens are
# QML (android/*.qml), in the same look as the desktop app.
SOURCES += android/main.cpp \
        android/signetdevicemanager.cpp \
        android/phoneentrymodel.cpp \
        android/phoneicons.cpp \
        android/phonesecurity.cpp \
        android/phoneui.cpp

HEADERS += android/signetdevicemanager.h \
    android/phoneentrymodel.h \
    android/phoneicons.h \
    android/phonesecurity.h \
    android/phoneui.h

RESOURCES += android/qml.qrc

# YubiKey unlock (NFC, or USB through a hub), same key maths as desktop.
include(hwkey/hwkey.pri)

# 64-bit ARM, which covers phones from roughly 2017 on.
ANDROID_ABIS = arm64-v8a
# Android 9 and later: the oldest Android that Qt 6.12 runs on.
ANDROID_MIN_SDK_VERSION = 28
# Android 17, the newest Android, which Qt 6.12 is made for. From Android
# 15 the app's window reaches under the status and navigation bars; Qt
# keeps the screens clear of them and SignetActivity colors them.
ANDROID_TARGET_SDK_VERSION = 37
# The version name and code come from version.pri.

ANDROID_PACKAGE_SOURCE_DIR = $$PWD/android/package

DISTFILES += \
    android/package/AndroidManifest.xml \
    android/package/build.gradle \
    android/package/res/xml/device_filter.xml \
    android/package/res/drawable/icon_foreground.xml \
    android/package/res/mipmap-anydpi/icon.xml \
    android/package/res/values/icon.xml \
    android/package/src/com/nthdimtech/SignetActivity.java \
    android/package/src/com/nthdimtech/SignetClipboard.java \
    android/package/src/com/nthdimtech/ClipboardClearService.java \
    android/package/src/com/nthdimtech/YubiKeyNfc.java \
    android/package/src/com/nthdimtech/YubiKeyUsb.java
}

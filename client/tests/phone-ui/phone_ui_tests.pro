# Tests for the Android app's screens (client/android/*.qml), run on a
# computer: every screen loads in every state with no QML errors, in the
# dark and the light theme, and the accounts list searches and sorts like
# the desktop app. QML mistakes only show when a screen is opened, so the
# Android build alone can't catch them.
#
# Build and run:  qmake && make && ./phone_ui_tests
# Pictures of every screen:  ./phone_ui_tests --shots DIR

QT = core gui qml quick svg testlib
CONFIG += console testcase
CONFIG -= app_bundle
TARGET = phone_ui_tests
TEMPLATE = app
QMAKE_CXXFLAGS += -std=c++11

CLIENT = $$PWD/../..
include($$CLIENT/version.pri)

SOURCES += tst_phoneui.cpp \
        $$CLIENT/android/phoneentrymodel.cpp \
        $$CLIENT/android/phoneicons.cpp \
        $$CLIENT/android/phoneui.cpp

HEADERS += $$CLIENT/android/phoneentrymodel.h \
        $$CLIENT/android/phoneicons.h \
        $$CLIENT/android/phoneui.h

RESOURCES += $$CLIENT/android/qml.qrc

INCLUDEPATH += $$CLIENT/android

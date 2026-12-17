#!/bin/sh
# Prints a qt.conf for MSYS2's static Qt 6 (mingw-w64-ucrt-x86_64-qt6-static).
# That package puts its headers in include/qt6 and its plugins, mkspecs and
# tools in share/qt6, but its qmake looks for them right under the prefix.
# Run in the MSYS2 UCRT64 shell:
#   sh .github/scripts/msys2-qt6-conf.sh > qt.conf
#   qmake6 -qtconf qt.conf client/client.pro CONFIG+=release
prefix=$(cygpath -m "${QT6_STATIC_PREFIX:-/ucrt64/qt6-static}")
cat <<EOF
[Paths]
Prefix=$prefix
Headers=include/qt6
Libraries=lib
Binaries=bin
LibraryExecutables=share/qt6/bin
Plugins=share/qt6/plugins
ArchData=share/qt6
Data=share/qt6
HostData=share/qt6
HostBinaries=bin
HostLibraries=lib
HostLibraryExecutables=share/qt6/bin
EOF

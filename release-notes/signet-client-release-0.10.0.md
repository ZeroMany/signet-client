Signet desktop client version 0.10.0 release notes

The first release of this copy of the Signet client, after the original
0.9.17.1 (21 May 2020).

### New features

- Unlock with your master password plus a YubiKey touch, and refresh the
  YubiKey challenge on a schedule

- Brand icons for entries, and importing your own icon pack

- Portable mode: keep settings next to the Signet program

- Build for Apple M-chip Macs

### Removed

- The client works offline: no update checks or other network use

- The firmware update option

### Security fixes

- USB device handling, clipboard clearing, links, CSV zip import, pass
  import, damaged entries, crash dumps, auto-logout and the export warning

- Opened passwords are wiped from memory after a minute

### Bug fixes

- Save the auto-lock setting on macOS

- Quit cleanly on Ctrl+C, kill or a closed terminal (Mac and Linux)

- The YubiKey note in the settings no longer gets cropped

### Other changes

- Every build (Windows, Linux, Mac and Android) now takes its version from
  one file, client/version.pri

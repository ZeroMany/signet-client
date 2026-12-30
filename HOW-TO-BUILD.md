Every app (Windows, Linux, Mac and Android) is built with Qt 6. The Android
app uses Qt 6.12 and runs on Android 9 and later (see
`.github/workflows/android.yml`).

### Automatic builds

Every pull request and every change to `main` builds the app for Windows,
Linux and Mac (see `.github/workflows/ci.yml`). To download a build, open the repository on
GitHub, click **Actions**, pick a run, and download the file listed under
**Artifacts**.

The steps below are for building on your own computer.

### Get submodules

If you got this source from a Git repository then before you can build you must get the repository's submodules:

	$ git submodule update --init

If you downloaded the source from an archive then the submodules are already included.

### GNU/Linux build steps

On Debian-based systems (Ubuntu, Linux Mint, etc.), install Signet Vibe's build dependencies:

	$ sudo apt-get install qt6-base-dev qt6-base-dev-tools qt6-svg-dev qmake6 libgl-dev libgcrypt20-dev zlib1g-dev libx11-dev libpcsclite-dev

On other systems, install the equivalent libraries for Qt 6 (with Svg), zlib, libX11, libgcrypt and pcsc-lite.

To use a YubiKey with Signet Vibe, the smart-card service must also be installed and running (see [YUBIKEY.md](YUBIKEY.md)):

	$ sudo apt-get install pcscd
	$ sudo systemctl enable --now pcscd.socket

To build, run qmake6 and then make:

	$ qmake6 client/client.pro CONFIG+=release

	$ make

`make` will create a `signet-vibe` binary that you can move elsewhere.

You will need to install the Signet's `udev` rule before the client will work. You can find the `udev` rule in `signet-base/signetdev/host/linux/50-signet.rules`. Use `sudo` to copy it to `/etc/udev/rules.d`:

	$ sudo cp signet-base/signetdev/host/linux/50-signet.rules /etc/udev/rules.d

### Mac OS build steps

These steps are for Macs with Apple M-chips (M1 and newer). Intel Macs are
no longer supported. The finished app needs macOS 15 Sequoia or newer.

First install [Homebrew](https://brew.sh). Then run:

	$ brew install qt libgcrypt

To build Signet Vibe run:

	$ export PATH="$(brew --prefix qt)/bin:$PATH"
	$ qmake client/client.pro CONFIG+=release
	$ make
	$ macdeployqt signet-vibe.app
	$ mv signet-vibe.app "Signet Vibe.app"
	$ codesign --force --deep --sign - "Signet Vibe.app"

The build creates `Signet Vibe.app`, which you can move to Applications.
Because the app isn't signed by Apple, the first time you open it macOS
will refuse. Open **System Settings → Privacy & Security**, scroll down,
and click **Open Anyway** next to the message about Signet Vibe.

### Windows build steps

First install [MSYS2](https://www.msys2.org). MSYS2 will provide a build environment and a package manager to download Signet Vibe's dependencies. Once MSYS2 is installed, launch the "MSYS2 UCRT64" shell and run:

	$ pacman -S mingw-w64-ucrt-x86_64-make mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-libatomic mingw-w64-ucrt-x86_64-qt6-static mingw-w64-ucrt-x86_64-harfbuzz mingw-w64-ucrt-x86_64-libtiff mingw-w64-ucrt-x86_64-libwebp mingw-w64-ucrt-x86_64-libpng mingw-w64-ucrt-x86_64-libjpeg-turbo mingw-w64-ucrt-x86_64-pcre2 mingw-w64-ucrt-x86_64-brotli mingw-w64-ucrt-x86_64-bzip2 mingw-w64-ucrt-x86_64-libb2 mingw-w64-ucrt-x86_64-zlib mingw-w64-ucrt-x86_64-libgcrypt mingw-w64-ucrt-x86_64-openssl mingw-w64-ucrt-x86_64-zstd

Now you can build:

	$ export PATH=/ucrt64/qt6-static/bin:$PATH
	$ sh .github/scripts/msys2-qt6-conf.sh > qt.conf
	$ qmake6 -qtconf qt.conf client/client.pro CONFIG+=release

MSYS2's static Qt 6 keeps its headers and tools in folders its `qmake6`
doesn't find by itself. The `qt.conf` file tells it where they are. For the
tests below, give `qmake6` the same `-qtconf` with the full path to that file.
	$ mingw32-make

This will build `signet-vibe.exe` in the `release` subdirectory. This executable is self-contained and you can copy it anywhere and run it.

### Running the tests

The YubiKey unlock feature has its own tests, which use a pretend YubiKey
and a pretend Signet, so they need no hardware. Build and run them from a
separate folder (on Linux use `qmake6`; on Windows use `mingw32-make` and `release/hwkey_tests.exe`):

	$ mkdir build-tests && cd build-tests
	$ qmake ../client/tests/hwkey/hwkey_tests.pro CONFIG+=release
	$ make
	$ ./hwkey_tests

Add `CONFIG+=qt_crypto` to the `qmake` line to run them with the crypto
code the Android app uses (Qt's HMAC instead of libgcrypt). The
known-answer test checks that both give exactly the same login keys.

The automatic builds run these tests on Windows, Linux and Mac (and on
Linux a second time with `qt_crypto`).

### Testing the Android app's screens on a computer

The phone app's screens (`client/android/*.qml`) can be tried without a
phone or a Signet. These tests open every screen in every state, in the
dark and the light theme, with pretend accounts, and fail on any mistake in
the screens. They need Qt 6, like the Android app (the automatic build uses
the same Qt 6.12). On Ubuntu 24.04: `qt6-declarative-dev`, `qt6-svg-dev`,
`qml6-module-qtquick-controls`, `qml6-module-qtquick-layouts`,
`qml6-module-qtquick-window`, `qml6-module-qtquick-templates`,
`qml6-module-qtqml-workerscript` and `xvfb`):

	$ mkdir build-screens && cd build-screens
	$ qmake6 ../client/tests/phone-ui/phone_ui_tests.pro CONFIG+=release
	$ make
	$ xvfb-run -a ./phone_ui_tests

`./phone_ui_tests --shots DIR` saves a picture of every screen in `DIR`
instead. The automatic Android build does both, and its
`signet-vibe-android-screens` download holds the pictures.

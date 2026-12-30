# Contributing

Thanks for your interest in Signet Vibe! This is an unofficial hobby fork of the original
[nthdimtech/signet-client](https://github.com/nthdimtech/signet-client), which
is no longer maintained.

## Ideas and bug reports

Open an [issue](../../issues). Tell us what you expected, what happened
instead, and which system you use (Windows, Linux or macOS). Screenshots help.

## Pull requests

Small, focused pull requests are welcome.

1. Fork the repository and create a branch from `main`.
2. Make your change. [HOW-TO-BUILD.md](HOW-TO-BUILD.md) explains how to build
   the app on your own computer.
3. Open a pull request into `main` and describe what it changes and why.

### Version numbers

Every pull request raises the app's version by one step. The version lives in
one place, [client/version.pri](client/version.pri), and every build
(Windows, Linux, Mac and Android) takes it from there.

While 1.0 is in beta, the step is the beta number: 1.0 Beta 1, then
1.0 Beta 2, and so on. The About window and the Android app show
"1.0 Beta 2". Underneath, the Windows file details, the Mac app and the
Android version code carry on from the original Signet client's last version,
0.9.17.1: 1.0 Alpha N was 0.9.18.N (the alpha ended at 1.0 Alpha 18), and
1.0 Beta N is 0.9.19.N, so 1.0 Beta 2 is 0.9.19.2. In
`client/version.pri`:

- add 1 to `SIGNET_VERSION_BETA`, and
- set `SIGNET_RELEASE_DATE` to today's date, written YYYYMMDD.

When 1.0 is released, set `SIGNET_VERSION_BETA` to 0. The version is then
1.0.0 everywhere, which is above every beta. After that, each pull request
adds 1 to `SIGNET_VERSION_MINOR` again.

The build checks this and fails if the version wasn't raised. If another pull
request with the same number merges first, raise yours again.

Every pull request is built automatically for Windows and Linux. Please make
sure the build passes. For larger changes, open an issue first so we can talk
about it before you spend time on it.

## Security problems

Please don't report security problems in public issues. See
[SECURITY.md](SECURITY.md) instead.

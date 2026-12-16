# Notes for Claude

- Every pull request raises the minor version by one in `client/version.pri`
  (`SIGNET_VERSION_MINOR`) and sets `SIGNET_RELEASE_DATE` to today (YYYYMMDD).
  It's the only place the version is set: the About dialog, the Mac
  Info.plist, the Windows file details and the Android app all read it.
  CI's `version` job fails a pull request that doesn't raise it. If main
  moved past your number before merging, merge main and raise it again.
  See CONTRIBUTING.md.
- The `macos` CI job often can't get an Apple-silicon runner from GitHub
  and ends up cancelled or timed out. Treat that as not this PR's problem
  and don't hold a PR for it. A real Mac build or test error still needs
  fixing.

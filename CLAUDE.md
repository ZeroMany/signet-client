# Notes for Claude

- Every pull request raises the version in `client/version.pri` and sets
  `SIGNET_RELEASE_DATE` to today (YYYYMMDD). During the 1.0 alpha that
  means adding 1 to `SIGNET_VERSION_ALPHA` ("1.0 Alpha 2", plain number
  0.9.18.2); after the alpha, it's `SIGNET_VERSION_MINOR` again.
  It's the only place the version is set: the About dialog, the Mac
  Info.plist, the Windows file details and the Android app all read it.
  CI's `version` job fails a pull request that doesn't raise it. If main
  moved past your number before merging, merge main and raise it again.
  See CONTRIBUTING.md.
- The `macos` CI job often can't get an Apple-silicon runner from GitHub
  and ends up cancelled or timed out. Treat that as not this PR's problem
  and don't hold a PR for it. A real Mac build or test error still needs
  fixing.

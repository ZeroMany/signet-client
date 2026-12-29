# mlkem-native, for sealed backups

ML-KEM-1024 (NIST FIPS 203), used to protect the key of a sealed backup
against future quantum computers (see client/desktop/backupseal.h).

- From: https://github.com/pq-code-package/mlkem-native
- Version: v2.1.0 (commit 4d69d6b0358e678e3a694ea1bb8404a41770f68e)
- License: Apache-2.0 OR ISC OR MIT, see LICENSE (Signet uses it under
  the MIT license, which fits with the GPL).
- Copied: `mlkem/mlkem_native.c`, `mlkem/mlkem_native.h` and `mlkem/src`,
  leaving out the assembly backends (`src/native`, `src/fips202/native`)
  and the upstream config file. Nothing upstream was changed.
- Added by Signet: `signet_mlkem_config.h` (ML-KEM-1024, plain C, no
  built-in randomness), `signet_mlkem1024.c` (builds it all as one file)
  and `signet_mlkem1024.h` (what the app includes).

To update, copy the same files from a newer release and run the tests in
client/tests/hwkey, which check ML-KEM-1024 against NIST's ACVP vectors.

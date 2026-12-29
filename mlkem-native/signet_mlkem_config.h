/*
 * Signet's build settings for mlkem-native (see README.signet.md).
 * SPDX-License-Identifier: Apache-2.0 OR ISC OR MIT
 *
 * Replaces the upstream mlkem_native_config.h: ML-KEM-1024 only, plain C
 * (no assembly backends, so every platform runs the same code), and no
 * functions that draw their own randomness: the app passes in random bytes
 * from libgcrypt, or bytes derived from the backup opening key.
 */
#ifndef MLK_CONFIG_H
#define MLK_CONFIG_H

#define MLK_CONFIG_PARAMETER_SET 1024
#define MLK_CONFIG_NAMESPACE_PREFIX signet_mlkem1024
#define MLK_CONFIG_NO_RANDOMIZED_API
#define MLK_CONFIG_INTERNAL_API_QUALIFIER static

#endif /* MLK_CONFIG_H */

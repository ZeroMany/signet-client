#ifndef HWKEY_LOGINKEY_H
#define HWKEY_LOGINKEY_H

// How the app turns your master password (and, if switched on, your
// YubiKey's answer) into the login key it sends to the Signet.
//
// The Signet never sees the password. It stores a random "salt" and a few
// "hash function" bytes, gives them to the app, and uses whatever 32-byte
// login key comes back to decrypt the vault key it keeps inside. So the
// login key is what protects the vault. When a YubiKey is switched on, the
// login key is mixed from BOTH the scrambled password and the YubiKey's
// answer, so neither one alone can open the vault.
//
// This file only does maths. It never talks to a device, a file or the
// network, which also makes it easy to test.

#include <QByteArray>
#include <QString>

namespace HwKey {

// First byte of the device's hash-function bytes: which recipe to use.
enum HashFunction {
	HASHFN_SCRYPT_LEGACY = 0,   // very old devices: fixed settings
	HASHFN_SCRYPT = 1,          // password only
	HASHFN_SCRYPT_YUBIKEY = 2   // password + YubiKey challenge-response
};

// How the YubiKey slot reads a challenge. Most slots (YubiKey Manager's
// default) accept shorter challenges and ignore trailing padding. Some
// older setups always use all 64 bytes. The app finds out which during
// set-up and remembers it, so the recovery secret gives the same answer.
enum PadMode {
	PAD_UNKNOWN = 0,
	PAD_VARIABLE = 1,
	PAD_FIXED64 = 2
};

// How the YubiKey's challenge is made (byte 7 of the hash-function bytes).
enum ChallengeRecipe {
	// From the salt alone. One recorded answer, or one touch of the
	// YubiKey, then serves every password guess against a backup.
	CHALLENGE_FROM_SALT = 1,
	// From the salt and the scrambled password. Each password guess
	// needs its own YubiKey answer, so someone holding the YubiKey has to
	// touch it once per guess. Every new setting uses this one; Signets
	// set up with the older recipe move to it at their next password
	// change or challenge refresh.
	CHALLENGE_FROM_PASSWORD = 2
};

enum {
	CHALLENGE_SIZE = 64,       // what the YubiKey command always takes
	CHALLENGE_DATA_SIZE = 32,  // the meaningful part, the rest is padding
	RESPONSE_SIZE = 20,        // HMAC-SHA1 answer
	MAX_SECRET_SIZE = 20,      // biggest secret a YubiKey slot can hold
	HASHFN_SIZE = 16,
	HWKEY_FORMAT_VERSION = CHALLENGE_FROM_PASSWORD // what new settings use
};

// The password scrambling ("Unlock time" in the app): scrypt with
// N = 2^log2N. Unlock time L is log2N = 11 + L.
enum {
	// The least work the app accepts from a Signet: unlock time 4
	// (N = 2^15, 32 MiB). Anything lower is refused, because a fake or
	// tampered Signet could ask for little work to get an easily cracked
	// form of the password.
	MIN_LOG2N = 15,
	// The default for new passwords: unlock time 6 (N = 2^17, 128 MiB),
	// the OWASP minimum for scrypt.
	RECOMMENDED_LOG2N = 17,
	MAX_LOG2N = 20
};

struct ScryptParams {
	unsigned int log2N = 0;
	unsigned int r = 0;
	unsigned int p = 0;
};

// What the device's hash-function bytes say about the hardware key.
struct Config {
	bool required = false; // true: a YubiKey must be used to unlock
	int slot = 0;          // YubiKey slot 1 or 2
	int padMode = PAD_UNKNOWN;
	// How the challenge is made (ChallengeRecipe): what the device has,
	// as parseHashfn() reads it. New settings use the newest.
	int challenge = HWKEY_FORMAT_VERSION;
};

// Reads the device's hash-function bytes. Returns false if they are
// damaged, unknown or ask for unsafe scrypt settings (less work than
// MIN_LOG2N). In that case the app must not send anything to the device.
bool parseHashfn(const QByteArray &hashfn, ScryptParams &scrypt, Config &cfg);

// True if the bytes are well formed but ask for less password scrambling
// than the app accepts: the oldest fixed recipe, or an unlock time below
// 4. parseHashfn() refuses these too; this only tells the two apart so
// the app can explain.
bool hashfnTooWeak(const QByteArray &hashfn);

// Makes new hash-function bytes with the given scrypt settings and
// hardware-key setting. cfg.required == false gives password-only bytes.
// A YubiKey setting gets the newest challenge recipe unless cfg.challenge
// names the older one (only tests do that, to stand in for older Signets).
QByteArray buildHashfn(const ScryptParams &scrypt, const Config &cfg);

// Scrambles the password with scrypt using the device's settings. This is
// the whole login key for password-only devices. Leaves `key` empty if the
// settings are not acceptable (see parseHashfn and hashfnTooWeak).
void passwordKey(const QString &password, const QByteArray &hashfn,
		 const QByteArray &salt, int keyLength, QByteArray &key);

// The 64-byte challenge sent to the YubiKey, made only from things the
// device and the password give, so every computer and phone gets the same
// challenge and nothing needs to be saved on disk. `padByte` selects the
// padding; normal use leaves it at -1 (automatic). Set-up uses a second
// padding to learn the slot's PadMode.
//
// challengeForSalt() is the older recipe (CHALLENGE_FROM_SALT), made from
// the device's salt alone. challengeForPassword() (CHALLENGE_FROM_PASSWORD)
// also mixes in the scrambled password, so a wrong password gives a
// different challenge, and the YubiKey's answer to it is no use for any
// other password.
QByteArray challengeForSalt(const QByteArray &salt, int padByte = -1);
QByteArray challengeForPassword(const QByteArray &salt, const QByteArray &passwordKey, int padByte = -1);
// The challenge for the recipe `cfg.challenge` names. Empty if unknown.
QByteArray challengeFor(const Config &cfg, const QByteArray &salt, const QByteArray &passwordKey,
			int padByte = -1);

// A padding byte that differs from both the challenge's last data byte and
// the automatic padding. Used only during set-up.
int alternatePadByte(const QByteArray &challenge);

// Mixes the scrambled password with the YubiKey's answer into the final
// login key. Both inputs are needed; changing either changes the result.
QByteArray combine(const QByteArray &passwordKey, const QByteArray &response, int keyLength);

// Computes the answer a YubiKey with this slot secret would give, without
// a YubiKey. Used for recovery and to check a typed-in secret at set-up.
QByteArray softwareResponse(const QByteArray &secret, const QByteArray &challenge, int padMode);

// Reads a slot secret typed as hexadecimal ("0123 abcd ...", spaces and
// dashes allowed). Returns false unless it is 1 to 20 bytes.
bool parseSecret(const QString &text, QByteArray &secret);

// Overwrites and empties a buffer holding something secret.
void wipe(QByteArray &data);
void wipe(QString &text);

// Compares two secrets without stopping at the first difference.
bool constantTimeEqual(const QByteArray &a, const QByteArray &b);

} // namespace HwKey

#endif

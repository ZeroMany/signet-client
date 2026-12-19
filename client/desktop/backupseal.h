#ifndef BACKUPSEAL_H
#define BACKUPSEAL_H

#include <QByteArray>
#include <QString>

//
// Sealed backups (security review A1). When sealing is on, every backup
// file is encrypted a second time, around the Signet's own encryption, so
// that a copied backup is no use without the YubiKey or a backup code
// written down on paper, even to someone who knows the master password.
//
// It works like a padlock. The app keeps only the open padlock (an X25519
// public key) in config.json: enough to lock a backup, never to open one.
// The key that opens it is rebuilt only when restoring:
//   - YubiKey: from the YubiKey's answer to a challenge used only for
//     backups (never for unlocking), so watching an unlock gives nothing.
//     The slot's recovery secret gives the same answer.
//   - Backup code: 32 random bytes the person writes down, shown as
//     letters and digits with a check for typos.
//
// Each backup gets a one-time key pair. Its private half and the padlock
// give a shared secret (X25519), HKDF-SHA256 turns that into an AES-256
// key, and AES-256-GCM encrypts the whole backup and detects any change.
// The one-time private half is then thrown away. The file starts with a
// readable header (which mode sealed it, the padlock's fingerprint, the
// one-time public key, the nonce), which the encryption also protects.
//
// Uses libgcrypt, so desktop only (backups are a desktop feature).
//
namespace BackupSeal
{
	enum Mode {
		MODE_OFF = 0,
		MODE_YUBIKEY = 1,
		MODE_CODE = 2
	};

	enum {
		KEY_SIZE = 32,          // X25519 keys and the AES-256 key
		FINGERPRINT_SIZE = 8,
		SEAL_SALT_SIZE = 32,
		HEADER_SIZE = 96,
		TAG_SIZE = 16
	};

	// What a sealed file's header says, readable without any key.
	struct Header {
		int version = 0;
		Mode mode = MODE_OFF;
		int slot = 0;           // YubiKey mode: the slot that sealed it
		int padMode = 0;        // YubiKey mode: HwKey::PadMode of that slot
		QByteArray fingerprint; // of the padlock that sealed it
		QByteArray sealSalt;    // YubiKey mode: picks the backup challenge
		QByteArray oneTimeKey;  // public half of the one-time key pair
		QByteArray nonce;
	};

	// The padlock and what's needed to seal with it (kept in config.json).
	struct Padlock {
		Mode mode = MODE_OFF;
		QByteArray publicKey;
		QByteArray sealSalt;    // YubiKey mode
		int slot = 0;           // YubiKey mode
		int padMode = 0;        // YubiKey mode
	};

	// True if the data starts like a sealed backup.
	bool isSealed(const QByteArray &fileStart);
	// Reads a sealed file's header. False if it isn't one, or is damaged.
	bool readHeader(const QByteArray &file, Header *header);

	// Seals a whole backup. Empty if the padlock is unusable.
	QByteArray seal(const QByteArray &plain, const Padlock &padlock);
	// Opens a sealed backup with the opening key. False, with nothing in
	// *plain, if the key is wrong or a single byte of the file changed.
	bool open(const QByteArray &file, const QByteArray &openingKey, QByteArray *plain);

	// The padlock that goes with an opening key. Empty if unusable.
	QByteArray padlockFor(const QByteArray &openingKey);
	// A short fingerprint of a padlock, and how it's shown: "1A2B 3C4D 5E6F 7A8B".
	QByteArray fingerprint(const QByteArray &padlock);
	QString fingerprintText(const QByteArray &fingerprint);

	// YubiKey mode: a new seal salt, the 64-byte challenge it picks (never
	// the same as any unlock challenge) and the opening key made from the
	// YubiKey's 20-byte answer.
	QByteArray newSealSalt();
	QByteArray challenge(const QByteArray &sealSalt);
	QByteArray keyFromResponse(const QByteArray &response, const QByteArray &sealSalt);

	// Backup code mode: a new opening key, how it's written down (11
	// groups of 5 letters and digits, the last ones a check), and reading
	// it back. Reading ignores spaces, dashes and case, and takes O for 0
	// and I or L for 1. False if it's mistyped.
	QByteArray newCodeKey();
	QString codeText(const QByteArray &openingKey);
	bool parseCode(const QString &text, QByteArray *openingKey);

	// Overwrites and empties a buffer holding something secret.
	void wipe(QByteArray &data);
}

#endif // BACKUPSEAL_H

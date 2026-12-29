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
// It works like a padlock. The app keeps only the open padlock (public
// keys) in config.json: enough to lock a backup, never to open one.
// The key that opens it is rebuilt only when restoring:
//   - YubiKey: from the YubiKey's answer to a challenge used only for
//     backups (never for unlocking), so watching an unlock gives nothing.
//     The slot's recovery secret gives the same answer.
//   - Backup code: 32 random bytes the person writes down, shown as
//     letters and digits with a check for typos.
//
// The padlock has two locks, and opening a backup needs both:
//   - X25519, as in the first version of sealing.
//   - ML-KEM-1024 (NIST FIPS 203), which is meant to stay safe even
//     against a future quantum computer, which could break X25519. Its
//     key pair is made from the same opening key, so nothing more is
//     needed to restore.
// Each backup gets a one-time X25519 key pair and a fresh ML-KEM
// encapsulation. The two shared secrets go through HKDF-SHA256 together
// to make one AES-256 key, so someone who breaks only one of the two still
// learns nothing. AES-256-GCM encrypts the whole backup and detects any
// change; the one-time secrets are then thrown away. The file starts with
// a readable header (format, which mode sealed it, the padlock's
// fingerprint, the one-time X25519 public key, the nonce, the ML-KEM
// ciphertext), which the encryption also protects.
//
// Format 1 (1.0 Beta 5 and 6) used X25519 alone. Those backups still open,
// and a padlock set up then (32 bytes) still seals format 1 backups until
// sealing is set up again.
//
// Uses libgcrypt and mlkem-native, so desktop only (backups are a desktop
// feature).
//
namespace BackupSeal
{
	enum Mode {
		MODE_OFF = 0,
		MODE_YUBIKEY = 1,
		MODE_CODE = 2
	};

	enum {
		KEY_SIZE = 32,          // X25519 keys, the opening key and the AES-256 key
		PQ_KEY_SIZE = 1568,     // ML-KEM-1024 encapsulation (public) key
		PQ_CIPHER_SIZE = 1568,  // ML-KEM-1024 ciphertext
		PADLOCK_SIZE = KEY_SIZE + PQ_KEY_SIZE, // X25519, then ML-KEM-1024
		OLD_PADLOCK_SIZE = KEY_SIZE,           // format 1: X25519 alone
		FINGERPRINT_SIZE = 8,
		SEAL_SALT_SIZE = 32,
		OLD_HEADER_SIZE = 96,                       // format 1
		HEADER_SIZE = OLD_HEADER_SIZE + PQ_CIPHER_SIZE, // format 2
		TAG_SIZE = 16
	};

	// What a sealed file's header says, readable without any key.
	struct Header {
		int version = 0;        // 1: X25519 alone; 2: X25519 and ML-KEM-1024
		int size = 0;           // bytes, before the encrypted backup
		Mode mode = MODE_OFF;
		int slot = 0;           // YubiKey mode: the slot that sealed it
		int padMode = 0;        // YubiKey mode: HwKey::PadMode of that slot
		QByteArray fingerprint; // of the padlock that sealed it
		QByteArray sealSalt;    // YubiKey mode: picks the backup challenge
		QByteArray oneTimeKey;  // public half of the one-time key pair
		QByteArray nonce;
		QByteArray pqCipher;    // format 2: the ML-KEM-1024 ciphertext
	};

	// The padlock and what's needed to seal with it (kept in config.json).
	struct Padlock {
		Mode mode = MODE_OFF;
		QByteArray publicKey;   // PADLOCK_SIZE, or OLD_PADLOCK_SIZE
		QByteArray sealSalt;    // YubiKey mode
		int slot = 0;           // YubiKey mode
		int padMode = 0;        // YubiKey mode
	};

	// True if the data starts like a sealed backup.
	bool isSealed(const QByteArray &fileStart);
	// Reads a sealed file's header. False if it isn't one, or is damaged.
	bool readHeader(const QByteArray &file, Header *header);

	// Seals a whole backup. Empty if the padlock is unusable. A padlock
	// from before ML-KEM (OLD_PADLOCK_SIZE) makes a format 1 backup.
	QByteArray seal(const QByteArray &plain, const Padlock &padlock);
	// Opens a sealed backup with the opening key. False, with nothing in
	// *plain, if the key is wrong or a single byte of the file changed.
	bool open(const QByteArray &file, const QByteArray &openingKey, QByteArray *plain);
	// True if the opening key is the one for this backup (its padlock has
	// the fingerprint in the header).
	bool fits(const QByteArray &openingKey, const Header &header);

	// The padlock that goes with an opening key, with both locks. Empty if
	// unusable.
	QByteArray padlockFor(const QByteArray &openingKey);
	// True if a padlock from config.json can seal: either kind, the right
	// size, and its ML-KEM key well formed.
	bool usable(const QByteArray &padlock);
	// True if it has the ML-KEM-1024 lock too (false: set up before it).
	bool postQuantum(const QByteArray &padlock);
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

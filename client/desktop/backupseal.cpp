#include "backupseal.h"

#include <QCryptographicHash>
#include <QStringList>

#include <cstring>

#include <gcrypt.h>

#include "hwkey/loginkey.h"
#include "signet_mlkem1024.h"

namespace {

const char MAGIC[] = "SGNTSEAL"; // 8 bytes, no terminator in the file
// Format 1: X25519 alone. Format 2: X25519 and ML-KEM-1024.
const int OLD_FORMAT_VERSION = 1;
const int FORMAT_VERSION = 2;
const int NONCE_SIZE = 12;
const int NONCE_AT = 84;
const char OLD_SEAL_INFO[] = "Signet sealed backup v1";
const char SEAL_INFO[] = "Signet sealed backup v2 (X25519 + ML-KEM-1024)";
const char PQ_SEED_SALT[] = "Signet backup seal";
const char PQ_SEED_INFO[] = "Signet backup seal ML-KEM-1024 key pair v2";
const int PQ_SEED_SIZE = 64;          // FIPS 203 KeyGen's d and z
const int PQ_SECRET_KEY_SIZE = MLKEM1024_SECRETKEYBYTES;
const char YUBIKEY_INFO[] = "Signet backup seal key v1 (YubiKey)";
const char CHALLENGE_INFO[] = "Signet backup seal challenge v1";
// Crockford's base32: no I, L, O or U, so a written code is hard to misread.
const char CODE_ALPHABET[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
const int CODE_CHECK_SIZE = 2;
const int CODE_CHARS = 55; // (32 + 2) bytes = 272 bits, in 5-bit letters
const int CODE_GROUP = 5;

QByteArray hmacSha256(const QByteArray &key, const QByteArray &data)
{
	gcry_md_hd_t h;
	if (gcry_md_open(&h, GCRY_MD_SHA256, GCRY_MD_FLAG_HMAC) != 0) {
		return QByteArray();
	}
	if (gcry_md_setkey(h, key.constData(), (size_t)key.size()) != 0) {
		gcry_md_close(h);
		return QByteArray();
	}
	gcry_md_write(h, data.constData(), (size_t)data.size());
	QByteArray out((const char *)gcry_md_read(h, GCRY_MD_SHA256), 32);
	gcry_md_close(h);
	return out;
}

// HKDF-SHA256 (RFC 5869), up to 255 blocks of 32 bytes.
QByteArray hkdf(const QByteArray &ikm, const QByteArray &salt, const char *info, int size)
{
	QByteArray prk = hmacSha256(salt, ikm);
	if (prk.isEmpty() || size <= 0 || size > 255 * 32) {
		BackupSeal::wipe(prk);
		return QByteArray();
	}
	QByteArray okm, t;
	for (int i = 1; okm.size() < size; i++) {
		QByteArray next = hmacSha256(prk, t + QByteArray(info) + char(i));
		BackupSeal::wipe(t);
		if (next.isEmpty()) {
			BackupSeal::wipe(okm);
			BackupSeal::wipe(prk);
			return QByteArray();
		}
		okm += next;
		t = next;
		BackupSeal::wipe(next);
	}
	BackupSeal::wipe(t);
	BackupSeal::wipe(prk);
	QByteArray out = okm.left(size);
	BackupSeal::wipe(okm);
	return out;
}

QByteArray hkdf32(const QByteArray &ikm, const QByteArray &salt, const char *info)
{
	return hkdf(ikm, salt, info, 32);
}

QByteArray randomBytes(int n)
{
	QByteArray b(n, 0);
	gcry_randomize(b.data(), (size_t)n, GCRY_STRONG_RANDOM);
	return b;
}

// X25519 (RFC 7748). The scalar is clamped here, as RFC 7748 says.
QByteArray x25519(const QByteArray &scalar, const QByteArray &point)
{
	if (scalar.size() != BackupSeal::KEY_SIZE || point.size() != BackupSeal::KEY_SIZE) {
		return QByteArray();
	}
	QByteArray k = scalar;
	k[0] = char((unsigned char)k[0] & 248);
	k[31] = char(((unsigned char)k[31] & 127) | 64);
	QByteArray out(BackupSeal::KEY_SIZE, 0);
	gpg_error_t err = gcry_ecc_mul_point(GCRY_ECC_CURVE25519, (unsigned char *)out.data(),
					     (const unsigned char *)k.constData(),
					     (const unsigned char *)point.constData());
	BackupSeal::wipe(k);
	if (err) {
		return QByteArray();
	}
	// An all-zero result means a bad point was given; never use it.
	if (out == QByteArray(BackupSeal::KEY_SIZE, 0)) {
		return QByteArray();
	}
	return out;
}

QByteArray basePoint()
{
	QByteArray p(BackupSeal::KEY_SIZE, 0);
	p[0] = 9;
	return p;
}

// One AES-256-GCM pass. `encrypt` false decrypts and checks the tag.
bool gcm(bool encrypt, const QByteArray &key, const QByteArray &nonce, const QByteArray &aad,
	 const QByteArray &in, QByteArray *out, QByteArray *tag)
{
	gcry_cipher_hd_t h;
	if (gcry_cipher_open(&h, GCRY_CIPHER_AES256, GCRY_CIPHER_MODE_GCM, GCRY_CIPHER_SECURE) != 0) {
		return false;
	}
	bool ok = gcry_cipher_setkey(h, key.constData(), (size_t)key.size()) == 0 &&
		  gcry_cipher_setiv(h, nonce.constData(), (size_t)nonce.size()) == 0 &&
		  gcry_cipher_authenticate(h, aad.constData(), (size_t)aad.size()) == 0;
	if (ok) {
		*out = QByteArray(in.size(), 0);
		gcry_cipher_final(h);
		if (encrypt) {
			ok = gcry_cipher_encrypt(h, out->data(), (size_t)out->size(), in.constData(), (size_t)in.size()) == 0;
			if (ok) {
				*tag = QByteArray(BackupSeal::TAG_SIZE, 0);
				ok = gcry_cipher_gettag(h, tag->data(), (size_t)tag->size()) == 0;
			}
		} else {
			ok = gcry_cipher_decrypt(h, out->data(), (size_t)out->size(), in.constData(), (size_t)in.size()) == 0 &&
			     gcry_cipher_checktag(h, tag->constData(), (size_t)tag->size()) == 0;
		}
		if (!ok) {
			BackupSeal::wipe(*out);
		}
	}
	gcry_cipher_close(h);
	return ok;
}

QByteArray sha256(const QByteArray &data)
{
	return QCryptographicHash::hash(data, QCryptographicHash::Sha256);
}

// The X25519 lock alone: the whole padlock in format 1.
QByteArray x25519Padlock(const QByteArray &openingKey)
{
	return x25519(openingKey, basePoint());
}

// The ML-KEM-1024 key pair that goes with an opening key: always the same
// one, made with FIPS 203's KeyGen from 64 bytes of HKDF of the key.
bool pqKeyPair(const QByteArray &openingKey, QByteArray *publicKey, QByteArray *secretKey)
{
	if (openingKey.size() != BackupSeal::KEY_SIZE) {
		return false;
	}
	QByteArray seed = hkdf(openingKey, QByteArray(PQ_SEED_SALT), PQ_SEED_INFO, PQ_SEED_SIZE);
	if (seed.size() != PQ_SEED_SIZE) {
		return false;
	}
	QByteArray pk(BackupSeal::PQ_KEY_SIZE, 0);
	QByteArray sk(PQ_SECRET_KEY_SIZE, 0);
	int err = signet_mlkem1024_keypair_derand((uint8_t *)pk.data(), (uint8_t *)sk.data(),
						  (const uint8_t *)seed.constData());
	BackupSeal::wipe(seed);
	if (err != 0) {
		BackupSeal::wipe(sk);
		return false;
	}
	*publicKey = pk;
	if (secretKey) {
		*secretKey = sk;
	}
	BackupSeal::wipe(sk);
	return true;
}

// Format 2: one AES-256 key from both shared secrets, tied to the one-time
// key, the ML-KEM ciphertext and the padlock they were made with.
QByteArray hybridKey(const QByteArray &pqShared, const QByteArray &x25519Shared,
		     const QByteArray &oneTimeKey, const QByteArray &pqCipher, const QByteArray &padlock)
{
	QByteArray ikm = pqShared + x25519Shared;
	QByteArray key = hkdf32(ikm, sha256(oneTimeKey + pqCipher + padlock), SEAL_INFO);
	BackupSeal::wipe(ikm);
	return key;
}

// Fills in the header that goes in front of a sealed backup.
QByteArray makeHeader(int version, const BackupSeal::Padlock &padlock, const QByteArray &oneTimePublic)
{
	QByteArray header(MAGIC, 8);
	header.append(char(version));
	header.append(char(padlock.mode));
	header.append(char(padlock.mode == BackupSeal::MODE_YUBIKEY ? padlock.slot : 0));
	header.append(char(padlock.mode == BackupSeal::MODE_YUBIKEY ? padlock.padMode : 0));
	header.append(BackupSeal::fingerprint(padlock.publicKey));
	header.append(padlock.mode == BackupSeal::MODE_YUBIKEY ? padlock.sealSalt :
		      QByteArray(BackupSeal::SEAL_SALT_SIZE, 0));
	header.append(oneTimePublic);
	header.append(randomBytes(NONCE_SIZE));
	Q_ASSERT(header.size() == BackupSeal::OLD_HEADER_SIZE);
	return header;
}

}

bool BackupSeal::isSealed(const QByteArray &fileStart)
{
	return fileStart.startsWith(QByteArray(MAGIC, 8));
}

bool BackupSeal::readHeader(const QByteArray &file, Header *h)
{
	if (file.size() < OLD_HEADER_SIZE + TAG_SIZE || !isSealed(file)) {
		return false;
	}
	const unsigned char *b = (const unsigned char *)file.constData();
	h->version = b[8];
	h->size = h->version == FORMAT_VERSION ? HEADER_SIZE : OLD_HEADER_SIZE;
	h->mode = (Mode)b[9];
	h->slot = b[10];
	h->padMode = b[11];
	h->fingerprint = file.mid(12, FINGERPRINT_SIZE);
	h->sealSalt = file.mid(20, SEAL_SALT_SIZE);
	h->oneTimeKey = file.mid(52, KEY_SIZE);
	h->nonce = file.mid(NONCE_AT, NONCE_SIZE);
	h->pqCipher = h->version == FORMAT_VERSION ? file.mid(OLD_HEADER_SIZE, PQ_CIPHER_SIZE) : QByteArray();
	if ((h->version != FORMAT_VERSION && h->version != OLD_FORMAT_VERSION) ||
	    file.size() < h->size + TAG_SIZE) {
		return false;
	}
	if (h->mode == MODE_YUBIKEY) {
		return (h->slot == 1 || h->slot == 2) &&
		       (h->padMode == HwKey::PAD_VARIABLE || h->padMode == HwKey::PAD_FIXED64);
	}
	return h->mode == MODE_CODE;
}

QByteArray BackupSeal::seal(const QByteArray &plain, const Padlock &padlock)
{
	if (!usable(padlock.publicKey) ||
	    (padlock.mode != MODE_YUBIKEY && padlock.mode != MODE_CODE) ||
	    (padlock.mode == MODE_YUBIKEY && padlock.sealSalt.size() != SEAL_SALT_SIZE)) {
		return QByteArray();
	}
	bool pq = postQuantum(padlock.publicKey);
	QByteArray x25519Lock = padlock.publicKey.left(KEY_SIZE);
	QByteArray oneTimePrivate = randomBytes(KEY_SIZE);
	QByteArray oneTimePublic = x25519(oneTimePrivate, basePoint());
	QByteArray shared = x25519(oneTimePrivate, x25519Lock);
	wipe(oneTimePrivate);
	if (oneTimePublic.isEmpty() || shared.isEmpty()) {
		wipe(shared);
		return QByteArray();
	}

	QByteArray header = makeHeader(pq ? FORMAT_VERSION : OLD_FORMAT_VERSION, padlock, oneTimePublic);
	QByteArray key;
	if (pq) {
		QByteArray coins = randomBytes(MLKEM_SYMBYTES);
		QByteArray pqCipher(PQ_CIPHER_SIZE, 0);
		QByteArray pqShared(MLKEM_BYTES, 0);
		int err = signet_mlkem1024_enc_derand((uint8_t *)pqCipher.data(), (uint8_t *)pqShared.data(),
						      (const uint8_t *)padlock.publicKey.constData() + KEY_SIZE,
						      (const uint8_t *)coins.constData());
		wipe(coins);
		if (err == 0) {
			key = hybridKey(pqShared, shared, oneTimePublic, pqCipher, padlock.publicKey);
		}
		wipe(pqShared);
		header.append(pqCipher);
		Q_ASSERT(header.size() == HEADER_SIZE);
	} else {
		key = hkdf32(shared, oneTimePublic + padlock.publicKey, OLD_SEAL_INFO);
	}
	wipe(shared);

	QByteArray cipher, tag;
	bool ok = !key.isEmpty() && gcm(true, key, header.mid(NONCE_AT, NONCE_SIZE), header, plain, &cipher, &tag);
	wipe(key);
	if (!ok) {
		return QByteArray();
	}
	return header + cipher + tag;
}

bool BackupSeal::open(const QByteArray &file, const QByteArray &openingKey, QByteArray *plain)
{
	plain->clear();
	Header h;
	if (!readHeader(file, &h) || openingKey.size() != KEY_SIZE) {
		return false;
	}
	QByteArray x25519Lock = x25519Padlock(openingKey);
	if (x25519Lock.isEmpty()) {
		return false;
	}
	QByteArray key;
	if (h.version == FORMAT_VERSION) {
		QByteArray pqLock, pqSecret;
		if (!pqKeyPair(openingKey, &pqLock, &pqSecret)) {
			return false;
		}
		QByteArray padlock = x25519Lock + pqLock;
		if (fingerprint(padlock) != h.fingerprint) {
			wipe(pqSecret);
			return false;
		}
		QByteArray pqShared(MLKEM_BYTES, 0);
		int err = signet_mlkem1024_dec((uint8_t *)pqShared.data(), (const uint8_t *)h.pqCipher.constData(),
					       (const uint8_t *)pqSecret.constData());
		wipe(pqSecret);
		QByteArray shared = x25519(openingKey, h.oneTimeKey);
		if (err == 0 && !shared.isEmpty()) {
			key = hybridKey(pqShared, shared, h.oneTimeKey, h.pqCipher, padlock);
		}
		wipe(pqShared);
		wipe(shared);
	} else {
		if (fingerprint(x25519Lock) != h.fingerprint) {
			return false;
		}
		QByteArray shared = x25519(openingKey, h.oneTimeKey);
		if (shared.isEmpty()) {
			return false;
		}
		key = hkdf32(shared, h.oneTimeKey + x25519Lock, OLD_SEAL_INFO);
		wipe(shared);
	}
	QByteArray tag = file.right(TAG_SIZE);
	QByteArray cipher = file.mid(h.size, file.size() - h.size - TAG_SIZE);
	bool ok = !key.isEmpty() && gcm(false, key, h.nonce, file.left(h.size), cipher, plain, &tag);
	wipe(key);
	return ok;
}

bool BackupSeal::fits(const QByteArray &openingKey, const Header &header)
{
	QByteArray padlock;
	if (header.version == FORMAT_VERSION) {
		padlock = padlockFor(openingKey);
	} else if (header.version == OLD_FORMAT_VERSION) {
		padlock = x25519Padlock(openingKey);
	}
	return !padlock.isEmpty() && fingerprint(padlock) == header.fingerprint;
}

QByteArray BackupSeal::padlockFor(const QByteArray &openingKey)
{
	QByteArray x25519Lock = x25519Padlock(openingKey);
	QByteArray pqLock;
	if (x25519Lock.isEmpty() || !pqKeyPair(openingKey, &pqLock, nullptr)) {
		return QByteArray();
	}
	return x25519Lock + pqLock;
}

bool BackupSeal::usable(const QByteArray &padlock)
{
	if (padlock.size() == OLD_PADLOCK_SIZE) {
		return true;
	}
	// FIPS 203's check on an encapsulation key: every number in range.
	return padlock.size() == PADLOCK_SIZE &&
	       signet_mlkem1024_check_pk((const uint8_t *)padlock.constData() + KEY_SIZE) == 0;
}

bool BackupSeal::postQuantum(const QByteArray &padlock)
{
	return padlock.size() == PADLOCK_SIZE;
}

QByteArray BackupSeal::fingerprint(const QByteArray &padlock)
{
	return sha256(QByteArray("Signet padlock") + padlock).left(FINGERPRINT_SIZE);
}

QString BackupSeal::fingerprintText(const QByteArray &fp)
{
	QString hex = QString::fromLatin1(fp.toHex().toUpper());
	QStringList groups;
	for (int i = 0; i < hex.size(); i += 4) {
		groups << hex.mid(i, 4);
	}
	return groups.join(' ');
}

QByteArray BackupSeal::newSealSalt()
{
	return randomBytes(SEAL_SALT_SIZE);
}

QByteArray BackupSeal::challenge(const QByteArray &sealSalt)
{
	// The unlock challenge is made from the Signet's salt the same way;
	// this one's "salt" is labelled and random, so the two never match.
	return HwKey::challengeForSalt(QByteArray(CHALLENGE_INFO) + sealSalt);
}

QByteArray BackupSeal::keyFromResponse(const QByteArray &response, const QByteArray &sealSalt)
{
	if (response.size() != HwKey::RESPONSE_SIZE || sealSalt.size() != SEAL_SALT_SIZE) {
		return QByteArray();
	}
	return hkdf32(response, sealSalt, YUBIKEY_INFO);
}

QByteArray BackupSeal::newCodeKey()
{
	return randomBytes(KEY_SIZE);
}

QString BackupSeal::codeText(const QByteArray &key)
{
	if (key.size() != KEY_SIZE) {
		return QString();
	}
	QByteArray data = key + sha256(key).left(CODE_CHECK_SIZE);
	QString text;
	int bits = 0;
	int have = 0;
	for (int i = 0; i < data.size(); i++) {
		bits = ((bits << 8) | (unsigned char)data[i]) & 0xffff;
		have += 8;
		while (have >= 5) {
			text += QLatin1Char(CODE_ALPHABET[(bits >> (have - 5)) & 31]);
			have -= 5;
		}
	}
	if (have > 0) {
		text += QLatin1Char(CODE_ALPHABET[(bits << (5 - have)) & 31]);
	}
	wipe(data);
	QStringList groups;
	for (int i = 0; i < text.size(); i += CODE_GROUP) {
		groups << text.mid(i, CODE_GROUP);
	}
	return groups.join('-');
}

bool BackupSeal::parseCode(const QString &typed, QByteArray *key)
{
	key->clear();
	QString clean;
	for (QChar ch : typed.toUpper()) {
		if (ch.isSpace() || ch == '-') {
			continue;
		}
		if (ch == 'O') {
			ch = '0';
		} else if (ch == 'I' || ch == 'L') {
			ch = '1';
		}
		clean += ch;
	}
	if (clean.size() != CODE_CHARS) {
		return false;
	}
	QByteArray data;
	int bits = 0;
	int have = 0;
	for (QChar ch : clean) {
		const char *at = strchr(CODE_ALPHABET, ch.toLatin1());
		if (!ch.toLatin1() || !at) {
			return false;
		}
		bits = ((bits << 5) | int(at - CODE_ALPHABET)) & 0xffff;
		have += 5;
		if (have >= 8) {
			data.append(char((bits >> (have - 8)) & 0xff));
			have -= 8;
		}
	}
	if (data.size() != KEY_SIZE + CODE_CHECK_SIZE) {
		wipe(data);
		return false;
	}
	QByteArray k = data.left(KEY_SIZE);
	bool ok = sha256(k).left(CODE_CHECK_SIZE) == data.mid(KEY_SIZE);
	wipe(data);
	if (!ok) {
		wipe(k);
		return false;
	}
	*key = k;
	return true;
}

void BackupSeal::wipe(QByteArray &data)
{
	HwKey::wipe(data);
}

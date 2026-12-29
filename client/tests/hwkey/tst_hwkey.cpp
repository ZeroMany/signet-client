// Tests for YubiKey unlock: set-up (enrolment), unlocking, wrong
// credentials, canceled touches, recovery, changing and removing the key,
// damaged settings, and that everything works offline.
//
// "FakeYubiKey" behaves like a YubiKey challenge-response slot.
// "FakeSignet" does exactly what the Signet firmware does with the login
// key (see attempt_login_256 and change_master_password_cmd in
// signet-base/firmware-hc/commands.c): AES-256 checks a known block and
// unwraps the vault key.

#include <QtTest>
#include <QSemaphore>
#include <QMutex>
#include <gcrypt.h>

#include "hwkey/loginkey.h"
#include "hwkey/yubikey.h"
#include "hwkey/loginkeybuilder.h"
#include "hwkey/rekey.h"
#include "hwkey/passwordstrength.h"
#include "hwkey/yubikeyhid.h"
#include "hwkey/yubikeyapdu.h"
#include "desktop/unlockmemory.h"
#include "desktop/backupseal.h"
#include "signet_mlkem1024.h"
#include "mlkem1024_vectors.h"

#ifdef QT_NETWORK_LIB
#error "The YubiKey feature and its tests must not use the network module"
#endif

using namespace HwKey;

namespace {

const int KEY_LEN = 32;

QByteArray randomBytes(int n)
{
	QByteArray b(n, 0);
	gcry_randomize(b.data(), (size_t)n, GCRY_STRONG_RANDOM);
	return b;
}

QByteArray aes(const QByteArray &key, const QByteArray &data, bool encrypt)
{
	gcry_cipher_hd_t h;
	gcry_cipher_open(&h, GCRY_CIPHER_AES256, GCRY_CIPHER_MODE_CBC, 0);
	gcry_cipher_setkey(h, key.constData(), (size_t)key.size());
	QByteArray iv(16, 0);
	gcry_cipher_setiv(h, iv.constData(), 16);
	QByteArray out(data.size(), 0);
	if (encrypt) {
		gcry_cipher_encrypt(h, out.data(), (size_t)out.size(), data.constData(), (size_t)data.size());
	} else {
		gcry_cipher_decrypt(h, out.data(), (size_t)out.size(), data.constData(), (size_t)data.size());
	}
	gcry_cipher_close(h);
	return out;
}

enum { OKAY = 0, BAD_PASSWORD = 1 };

class FakeSignet
{
public:
	QByteArray hashfn;
	QByteArray salt;
	QByteArray authRand;
	QByteArray authRandCt;
	QByteArray vaultKeyCt;
	QByteArray vaultKey; // kept only so tests can check it survives

	// A Signet set up with a password only, using the quickest scrypt
	// settings the app still accepts (unlock time 4).
	static FakeSignet create(const QString &password)
	{
		FakeSignet s;
		ScryptParams p;
		p.log2N = MIN_LOG2N;
		p.r = 8;
		p.p = 1;
		s.hashfn = buildHashfn(p, Config());
		s.salt = randomBytes(32);
		s.authRand = randomBytes(32);
		s.vaultKey = randomBytes(32);
		QByteArray key;
		passwordKey(password, s.hashfn, s.salt, KEY_LEN, key);
		s.authRandCt = aes(key, s.authRand, true);
		s.vaultKeyCt = aes(key, s.vaultKey, true);
		return s;
	}

	int login(const QByteArray &key) const
	{
		if (key.size() != 32 || aes(key, authRand, true) != authRandCt) {
			return BAD_PASSWORD;
		}
		return aes(key, vaultKeyCt, false) == vaultKey ? OKAY : BAD_PASSWORD;
	}

	int changeMasterPassword(const QByteArray &oldKey, const QByteArray &newKey,
				 const QByteArray &newHashfn, const QByteArray &newSalt)
	{
		if (login(oldKey) != OKAY) {
			return BAD_PASSWORD;
		}
		QByteArray vk = aes(oldKey, vaultKeyCt, false);
		authRandCt = aes(newKey, authRand, true);
		vaultKeyCt = aes(newKey, vk, true);
		hashfn = newHashfn;
		salt = newSalt;
		return OKAY;
	}
};

class FakeYubiKey : public ChallengeResponder
{
public:
	QMutex lock;
	QByteArray secret;
	int slot = 2;
	int padMode = PAD_VARIABLE;
	int delayMs = 60;       // a "touch" takes this long
	Status forced = STATUS_OK;
	quint32 serial = 1234567;
	bool block = false;     // wait until release() (for cancel tests)
	int fastAnswers = 0;    // this many calls answer at once (finger already on the key)
	bool reportsWait = false; // says it blinked and waited, however fast it answers
	QSemaphore released;
	QAtomicInt calls;

	Status challengeResponse(int s, const QByteArray &challenge, QByteArray &response,
				 quint32 *serialOut, const QAtomicInt *cancel, bool *waitedForTouch) override
	{
		calls.fetchAndAddOrdered(1);
		QMutexLocker l(&lock);
		if (serialOut) {
			*serialOut = serial;
		}
		bool shouldBlock = block;
		int delay = delayMs;
		if (fastAnswers > 0) {
			fastAnswers--;
			delay = 0;
		}
		if (waitedForTouch) {
			*waitedForTouch = reportsWait;
		}
		Status f = forced;
		QByteArray sec = secret;
		int pm = padMode;
		int mySlot = slot;
		l.unlock();
		Q_UNUSED(cancel);
		if (shouldBlock) {
			released.acquire();
		}
		QThread::msleep((unsigned long)delay);
		if (f != STATUS_OK) {
			return f;
		}
		if (s != mySlot) {
			return STATUS_SLOT_NOT_CONFIGURED;
		}
		response = softwareResponse(sec, challenge, pm);
		return STATUS_OK;
	}
};

// Behaves like a YubiKey's OTP application reached as a smart card, the
// way the Android app reaches it over NFC.
class SimCard : public ApduTransport
{
public:
	QByteArray secret = QByteArray(20, 0x5c);
	int slot = 2;
	bool isYubiKey = true;
	bool chunked = false;    // answer in pieces ("61 xx", then GET RESPONSE)
	int loseAfter = -1;      // stop answering after this many commands
	quint32 serial = 0x00a1b2c3;
	QList<QByteArray> sent;

	bool transmit(const QByteArray &apdu, QByteArray &reply) override
	{
		sent.append(apdu);
		if (loseAfter >= 0 && sent.size() > loseAfter) {
			return false;
		}
		const unsigned char *a = (const unsigned char *)apdu.constData();
		QByteArray ok = QByteArray::fromHex("9000");
		if (a[1] == 0xA4) {
			bool otp = apdu.mid(5) == QByteArray::fromHex("a0000005272001");
			reply = (otp && isYubiKey) ? QByteArray::fromHex("0507029000") : QByteArray::fromHex("6a82");
			return true;
		}
		if (a[1] == 0xC0) {
			reply = m_rest + ok;
			m_rest.clear();
			return true;
		}
		if (a[1] != 0x01) {
			reply = QByteArray::fromHex("6d00");
			return true;
		}
		if (a[2] == 0x10) {
			reply = QByteArray::fromHex(QByteArray::number(serial, 16).rightJustified(8, '0')) + ok;
			return true;
		}
		int s = a[2] == 0x30 ? 1 : (a[2] == 0x38 ? 2 : 0);
		if (s == 0 || apdu.size() != 5 + CHALLENGE_SIZE || a[4] != CHALLENGE_SIZE) {
			reply = QByteArray::fromHex("6a86");
			return true;
		}
		if (s != slot) {
			reply = ok; // empty slot: no data
			return true;
		}
		QByteArray resp = softwareResponse(secret, apdu.mid(5), PAD_VARIABLE);
		if (chunked) {
			m_rest = resp.mid(8);
			reply = resp.left(8) + QByteArray::fromHex("610c");
		} else {
			reply = resp + ok;
		}
		return true;
	}
private:
	QByteArray m_rest;
};

// Behaves like a YubiKey's keyboard interface at the feature-report level.
class SimHidKey : public OtpHidDevice
{
public:
	QByteArray secret = QByteArray(20, 0x5c);
	int touchPolls = 3;        // polls spent "blinking" before the touch
	bool neverTouched = false; // gives up after blinking
	bool noData = false;       // slot not set up for challenge-response
	bool corruptAnswer = false;
	quint32 serial = 0x00a1b2c3;
	int resets = 0;
	int badFrames = 0;
	QByteArray lastPayload;
	unsigned char lastCmd = 0;

	void pause(int) override {}

	bool setFeature(const unsigned char r[8]) override
	{
		if (r[7] == 0xff) {
			resets++;
			m_answer.clear();
			m_state = IDLE;
			return true;
		}
		if (!(r[7] & 0x80)) {
			return false;
		}
		int seq = r[7] & 0x1f;
		if (seq == 0) {
			memset(m_frame, 0, sizeof(m_frame));
		}
		memcpy(m_frame + seq * 7, r, 7);
		if (seq == 9) {
			frameDone();
		}
		return true;
	}

	bool getFeature(unsigned char r[8]) override
	{
		memset(r, 0, 8);
		switch (m_state) {
		case IDLE:
			break;
		case WAITING:
			if (m_polls-- > 0) {
				r[7] = 0x20 | 0x0f; // blinking
			} else if (neverTouched || noData) {
				m_state = IDLE;
			} else {
				m_state = SENDING;
				r[7] = 0x20;
			}
			break;
		case SENDING:
			if (m_seq * 7 < m_answer.size()) {
				memcpy(r, m_answer.constData() + m_seq * 7, 7);
				r[7] = (unsigned char)(0x40 | m_seq);
				m_seq++;
			} else {
				r[7] = 0x40; // wrapped back to 0: done
			}
			break;
		}
		return true;
	}

private:
	enum { IDLE, WAITING, SENDING } m_state = IDLE;
	unsigned char m_frame[70];
	QByteArray m_answer;
	int m_seq = 0;
	int m_polls = 0;

	void frameDone()
	{
		// The checksum covers the 64 data bytes; it sits after the command byte.
		if (otpCrc(m_frame, 64) != (quint16)(m_frame[65] | (m_frame[66] << 8))) {
			badFrames++;
			return;
		}
		lastCmd = m_frame[64];
		lastPayload = QByteArray((const char *)m_frame, 64);
		QByteArray body;
		if (lastCmd == OTP_CMD_DEVICE_SERIAL) {
			body.append((char)(serial >> 24)).append((char)(serial >> 16))
			    .append((char)(serial >> 8)).append((char)serial);
			m_polls = 0;
		} else {
			// Variable-length challenge, as YubiKey Manager sets it up.
			body = softwareResponse(secret, lastPayload, PAD_VARIABLE);
			m_polls = touchPolls;
		}
		quint16 crc = (quint16)~otpCrc((const unsigned char *)body.constData(), body.size());
		body.append((char)(crc & 0xff)).append((char)(crc >> 8));
		if (corruptAnswer) {
			body[0] = (char)(body.at(0) ^ 1);
		}
		while (body.size() % 7) {
			body.append((char)0);
		}
		m_answer = body;
		m_seq = 0;
		m_state = (lastCmd == OTP_CMD_DEVICE_SERIAL) ? SENDING : WAITING;
	}
};

QString hexOf(const QByteArray &b)
{
	return QString::fromLatin1(b.toHex());
}

} // namespace

class HwKeyTest : public QObject
{
	Q_OBJECT

	FakeYubiKey *m_key;
	QByteArray m_secret;

	// Runs a Rekey to the end. Returns its status.
	int runRekey(Rekey &r, const Rekey::Request &req, bool answerBackup = true)
	{
		QSignalSpy spy(&r, SIGNAL(finished(int)));
		if (answerBackup) {
			connect(&r, &Rekey::backupKeyNeeded, &r, &Rekey::continueWithBackupKey);
		}
		r.start(req);
		if (spy.isEmpty()) {
			spy.wait(20000);
		}
		return spy.isEmpty() ? -1 : spy.first().first().toInt();
	}

	int runBuilder(LoginKeyBuilder &b, const FakeSignet &dev, const QString &password,
		       const QByteArray &recovery = QByteArray())
	{
		QSignalSpy spy(&b, SIGNAL(finished(int)));
		b.start(password, dev.hashfn, dev.salt, KEY_LEN, recovery);
		if (spy.isEmpty()) {
			spy.wait(20000);
		}
		return spy.isEmpty() ? -1 : spy.first().first().toInt();
	}

	Rekey::Request enableRequest(const FakeSignet &dev, const QString &password)
	{
		Rekey::Request req;
		req.oldPassword = password;
		req.newPassword = password;
		req.oldHashfn = dev.hashfn;
		req.oldSalt = dev.salt;
		ScryptParams sp;
		Config c;
		parseHashfn(dev.hashfn, sp, c);
		req.newScrypt = sp;
		req.newRequired = true;
		req.newSlot = 2;
		req.proof = Rekey::PROOF_SECRET;
		req.proofSecret = m_secret;
		req.keyLength = KEY_LEN;
		return req;
	}

	// Turns the YubiKey on for `dev` and checks it worked.
	void enable(FakeSignet &dev, const QString &password)
	{
		Rekey r;
		QCOMPARE(runRekey(r, enableRequest(dev, password)), (int)STATUS_OK);
		QByteArray oldKey = r.takeOldKey();
		QByteArray newKey = r.takeNewKey();
		QCOMPARE(dev.changeMasterPassword(oldKey, newKey, r.newHashfn(), r.newSalt()), (int)OKAY);
	}

private slots:
	void initTestCase()
	{
		QVERIFY(gcry_check_version(nullptr));
		gcry_control(GCRYCTL_INITIALIZATION_FINISHED, 0);
		m_key = new FakeYubiKey();
		setResponderForTesting(m_key);
		setMinimumTouchMsForTesting(30);
		setRetryPauseMsForTesting(40);
	}

	void cleanupTestCase()
	{
		setResponderForTesting(nullptr);
		delete m_key;
	}

	void init()
	{
		m_secret = QByteArray::fromHex("0123456789abcdef0123456789abcdef01234567");
		QMutexLocker l(&m_key->lock);
		m_key->secret = m_secret;
		m_key->slot = 2;
		m_key->padMode = PAD_VARIABLE;
		m_key->delayMs = 60;
		m_key->forced = STATUS_OK;
		m_key->serial = 1234567;
		m_key->block = false;
		m_key->fastAnswers = 0;
		m_key->reportsWait = false;
		m_key->calls.storeRelease(0);
	}

	// ---- The maths ----

	void hashfnRoundTrip()
	{
		ScryptParams p;
		p.log2N = 15;
		p.r = 8;
		p.p = 1;
		Config c;
		c.required = true;
		c.slot = 1;
		c.padMode = PAD_FIXED64;
		QByteArray h = buildHashfn(p, c);
		QCOMPARE(h.size(), (int)HASHFN_SIZE);
		QCOMPARE((int)(unsigned char)h.at(0), (int)HASHFN_SCRYPT_YUBIKEY);
		ScryptParams p2;
		Config c2;
		QVERIFY(parseHashfn(h, p2, c2));
		QCOMPARE(p2.log2N, 15u);
		QCOMPARE(p2.r, 8u);
		QCOMPARE(p2.p, 1u);
		QVERIFY(c2.required);
		QCOMPARE(c2.slot, 1);
		QCOMPARE(c2.padMode, (int)PAD_FIXED64);

		// Password-only bytes look exactly like the original app's.
		QByteArray plain = buildHashfn(p, Config());
		QCOMPARE((int)plain.at(0), 1);
		QVERIFY(parseHashfn(plain, p2, c2));
		QVERIFY(!c2.required);
	}

	void damagedSettingsAreRefused()
	{
		ScryptParams p;
		p.log2N = 15;
		p.r = 8;
		p.p = 1;
		Config c;
		c.required = true;
		c.slot = 2;
		c.padMode = PAD_VARIABLE;
		QByteArray good = buildHashfn(p, c);
		ScryptParams sp;
		Config cfg;

		QByteArray bad = good; bad[5] = 3;      // no slot 3
		QVERIFY(!parseHashfn(bad, sp, cfg));
		bad = good; bad[6] = 0;                 // unknown padding
		QVERIFY(!parseHashfn(bad, sp, cfg));
		bad = good; bad[7] = 9;                 // unknown version
		QVERIFY(!parseHashfn(bad, sp, cfg));
		bad = good; bad[12] = 1;                // junk at the end
		QVERIFY(!parseHashfn(bad, sp, cfg));
		bad = good; bad[0] = 7;                 // unknown recipe
		QVERIFY(!parseHashfn(bad, sp, cfg));
		bad = good; bad[1] = 4;                 // unsafe, far too little work
		QVERIFY(!parseHashfn(bad, sp, cfg));
		QVERIFY(hashfnTooWeak(bad));
		QVERIFY(!hashfnTooWeak(good));
		bad = good; bad[7] = 9;
		QVERIFY(!hashfnTooWeak(bad));           // damaged, not weak
		QVERIFY(!parseHashfn(good.left(6), sp, cfg));

		// And nothing is produced for them.
		QByteArray key;
		bad = good; bad[5] = 3;
		passwordKey("pw", bad, randomBytes(32), KEY_LEN, key);
		QVERIFY(key.isEmpty());
	}

	void weakHashingIsRefused()
	{
		// Unlock times 1 to 3 (N = 2^12 to 2^14) and the oldest fixed
		// recipe: the app works out no key at all, so nothing is sent.
		for (unsigned int log2N = 12; log2N < MIN_LOG2N; log2N++) {
			ScryptParams p;
			p.log2N = log2N;
			p.r = 8;
			p.p = 1;
			for (bool yubiKey : {false, true}) {
				Config c;
				c.required = yubiKey;
				c.slot = 2;
				c.padMode = PAD_VARIABLE;
				QByteArray h = buildHashfn(p, c);
				ScryptParams sp;
				Config cfg;
				QVERIFY(!parseHashfn(h, sp, cfg));
				QVERIFY(hashfnTooWeak(h));
				QByteArray key;
				passwordKey("pw", h, randomBytes(32), KEY_LEN, key);
				QVERIFY(key.isEmpty());
				LoginKeyBuilder b;
				QSignalSpy spy(&b, SIGNAL(finished(int)));
				b.start("pw", h, randomBytes(32), KEY_LEN);
				QVERIFY(spy.wait(20000));
				QCOMPARE(spy.first().first().toInt(), (int)STATUS_WEAK_SETTINGS);
			}
		}
		QByteArray legacy(HASHFN_SIZE, 0);
		QVERIFY(hashfnTooWeak(legacy));
		QByteArray key;
		passwordKey("pw", legacy, randomBytes(32), KEY_LEN, key);
		QVERIFY(key.isEmpty());
		QCOMPARE(m_key->calls.loadAcquire(), 0); // the YubiKey was never asked
	}

	void challengeDependsOnPassword()
	{
		QByteArray salt = randomBytes(32);
		QByteArray pk1 = randomBytes(32);
		QByteArray pk2 = pk1; pk2[0] = (char)(pk2.at(0) ^ 1);
		QByteArray c1 = challengeForPassword(salt, pk1);
		QCOMPARE(c1.size(), (int)CHALLENGE_SIZE);
		QCOMPARE(c1, challengeForPassword(salt, pk1));          // stable
		QVERIFY(c1 != challengeForPassword(salt, pk2));         // other password
		QVERIFY(c1 != challengeForPassword(randomBytes(32), pk1)); // other salt
		QVERIFY(c1 != challengeForSalt(salt));
		QVERIFY(challengeForPassword(salt, QByteArray()).isEmpty());
		char pad = c1.at(CHALLENGE_SIZE - 1);
		QVERIFY(c1.at(CHALLENGE_DATA_SIZE - 1) != pad);
		Config cfg;
		cfg.challenge = CHALLENGE_FROM_SALT;
		QCOMPARE(challengeFor(cfg, salt, pk1), challengeForSalt(salt));
		cfg.challenge = CHALLENGE_FROM_PASSWORD;
		QCOMPARE(challengeFor(cfg, salt, pk1), c1);
		cfg.challenge = 7;
		QVERIFY(challengeFor(cfg, salt, pk1).isEmpty());
	}

	void wrongPasswordAsksADifferentChallenge()
	{
		FakeSignet dev = FakeSignet::create("right");
		enable(dev, "right");
		// The YubiKey sees a different challenge for every password, so
		// its answer for one guess is no use for the next.
		QByteArray pkRight, pkWrong;
		passwordKey("right", dev.hashfn, dev.salt, KEY_LEN, pkRight);
		passwordKey("wrong", dev.hashfn, dev.salt, KEY_LEN, pkWrong);
		QVERIFY(challengeForPassword(dev.salt, pkRight) != challengeForPassword(dev.salt, pkWrong));
		LoginKeyBuilder b;
		QCOMPARE(runBuilder(b, dev, "wrong"), (int)STATUS_OK);
		QCOMPARE(dev.login(b.takeKey()), (int)BAD_PASSWORD);
	}

	void olderRecipeStillUnlocksAndMovesOnAtRefresh()
	{
		// A Signet set up by 1.0 Alpha 18 or earlier.
		FakeSignet dev = FakeSignet::create("pw");
		QByteArray pk;
		passwordKey("pw", dev.hashfn, dev.salt, KEY_LEN, pk);
		ScryptParams sp;
		Config c;
		QVERIFY(parseHashfn(dev.hashfn, sp, c));
		c.required = true;
		c.slot = 2;
		c.padMode = PAD_VARIABLE;
		c.challenge = CHALLENGE_FROM_SALT;
		QByteArray oldHashfn = buildHashfn(sp, c);
		QByteArray answer = softwareResponse(m_secret, challengeForSalt(dev.salt), PAD_VARIABLE);
		QCOMPARE(dev.changeMasterPassword(pk, combine(pk, answer, KEY_LEN), oldHashfn, dev.salt), (int)OKAY);
		QVERIFY(parseHashfn(dev.hashfn, sp, c));
		QCOMPARE(c.challenge, (int)CHALLENGE_FROM_SALT);

		LoginKeyBuilder b;
		QCOMPARE(runBuilder(b, dev, "pw"), (int)STATUS_OK);
		QCOMPARE(dev.login(b.takeKey()), (int)OKAY);

		// A refresh (or a password change) moves it to the newer recipe.
		Rekey r;
		QCOMPARE(runRekey(r, refreshRequest(dev, "pw")), (int)STATUS_OK);
		QCOMPARE(dev.changeMasterPassword(r.takeOldKey(), r.takeNewKey(), r.newHashfn(), r.newSalt()), (int)OKAY);
		QVERIFY(parseHashfn(dev.hashfn, sp, c));
		QCOMPARE(c.challenge, (int)CHALLENGE_FROM_PASSWORD);
		QCOMPARE(c.slot, 2);
		QCOMPARE(c.padMode, (int)PAD_VARIABLE);
		LoginKeyBuilder after;
		QCOMPARE(runBuilder(after, dev, "pw"), (int)STATUS_OK);
		QCOMPARE(dev.login(after.takeKey()), (int)OKAY);
		// The recovery secret still works after the move.
		LoginKeyBuilder recovery;
		QCOMPARE(runBuilder(recovery, dev, "pw", m_secret), (int)STATUS_OK);
		QCOMPARE(dev.login(recovery.takeKey()), (int)OKAY);
	}

	void passwordStrength()
	{
		const char *weak[] = {
			"password", "P@ssw0rd123", "Summer2024!", "Tr0ub4dor&3", "iloveyou2",
			"Jennifer1990", "aaaaaaaaaaaaaaaa", "abcdefghijkl", "qwertyuiop123", "hunter2",
			"12345678", "signet", "",
		};
		for (const char *pw : weak) {
			PasswordStrength r = ratePassword(QString::fromUtf8(pw));
			QVERIFY2(!r.acceptable(), pw);
			QCOMPARE(r.label, QString("Too weak"));
			QVERIFY(!r.advice.isEmpty());
		}
		const char *fine[] = {
			"correct horse battery staple", "tulip anchor velvet orbit canyon",
			"xK9$mQ2vL7#pR4", "Zr8kLp2Q",
		};
		for (const char *pw : fine) {
			QVERIFY2(ratePassword(QString::fromUtf8(pw)).acceptable(), pw);
		}
		// Six random words: strong.
		QCOMPARE(ratePassword("tulip anchor velvet orbit canyon lemon").rating, PASSWORD_STRONG);
		// More words, never a lower rating.
		QVERIFY(ratePassword("tulip anchor velvet").bits < ratePassword("tulip anchor velvet orbit").bits);
	}

	void characterCounts()
	{
		CharacterCounts n = countCharacters(QString::fromUtf8("Tulip 42 \u00e9t\u00c9! \xf0\x9f\x94\x91"));
		QCOMPARE(n.length, 15);
		QCOMPARE(n.count[CHAR_LOWER], 6);  // u l i p, the accented e, t
		QCOMPARE(n.count[CHAR_UPPER], 2);  // T and the accented capital E
		QCOMPARE(n.count[CHAR_DIGIT], 2);
		QCOMPARE(n.count[CHAR_SYMBOL], 5); // three spaces, "!" and the key emoji
		QCOMPARE(characterType(' '), CHAR_SYMBOL);
		QCOMPARE(characterType(QChar(0x4e2d)), CHAR_LOWER); // a letter with no capital
		CharacterCounts none = countCharacters(QString());
		QCOMPARE(none.length, 0);
		QCOMPARE(none.count[CHAR_SYMBOL], 0);
	}

	void challengeIsStableAndPadded()
	{
		QByteArray salt = randomBytes(32);
		QByteArray c1 = challengeForSalt(salt);
		QCOMPARE(c1.size(), (int)CHALLENGE_SIZE);
		QCOMPARE(c1, challengeForSalt(salt));               // same salt, same challenge
		QVERIFY(c1 != challengeForSalt(randomBytes(32)));   // new salt, new challenge
		char pad = c1.at(CHALLENGE_SIZE - 1);
		QVERIFY(c1.at(CHALLENGE_DATA_SIZE - 1) != pad);
		for (int i = CHALLENGE_DATA_SIZE; i < CHALLENGE_SIZE; i++) {
			QCOMPARE(c1.at(i), pad);
		}
		QByteArray c2 = challengeForSalt(salt, alternatePadByte(c1));
		QCOMPARE(c1.left(CHALLENGE_DATA_SIZE), c2.left(CHALLENGE_DATA_SIZE));
		QVERIFY(c1 != c2);
	}

	void softwareResponseMatchesHmacSha1()
	{
		// RFC 2202 test case 1.
		QByteArray secret(20, 0x0b);
		QByteArray challenge = QByteArray("Hi There") + QByteArray(56, 0);
		QCOMPARE(hexOf(softwareResponse(secret, challenge, PAD_VARIABLE)),
			 QString("b617318655057264e28bc0b6fb378c8ef146be00"));
		// Fixed mode hashes all 64 bytes, so it differs.
		QVERIFY(softwareResponse(secret, challenge, PAD_FIXED64) !=
			softwareResponse(secret, challenge, PAD_VARIABLE));
	}

	void combineNeedsBoth()
	{
		QByteArray pw = randomBytes(32);
		QByteArray r = randomBytes(20);
		QByteArray k = combine(pw, r, KEY_LEN);
		QCOMPARE(k.size(), KEY_LEN);
		QVERIFY(k != pw);
		QByteArray otherR = r; otherR[0] = (char)(otherR.at(0) ^ 1);
		QByteArray otherPw = pw; otherPw[0] = (char)(otherPw.at(0) ^ 1);
		QVERIFY(combine(pw, otherR, KEY_LEN) != k);
		QVERIFY(combine(otherPw, r, KEY_LEN) != k);
		QVERIFY(combine(pw, QByteArray(), KEY_LEN).isEmpty());
	}

	void parseSecretFormats()
	{
		QByteArray s;
		QVERIFY(parseSecret("0123 4567-89ab:CDEF 0123 4567 89ab cdef 0123 4567", s));
		QCOMPARE(s, QByteArray::fromHex("0123456789abcdef0123456789abcdef01234567"));
		QVERIFY(!parseSecret("xyz", s));
		QVERIFY(!parseSecret("abc", s));                       // odd length
		QVERIFY(!parseSecret(QString(42, 'a'), s));            // too long
		QVERIFY(!parseSecret("", s));
	}

	// ---- Set-up (enrolment) ----

	void enrolWithSecretThenUnlock()
	{
		FakeSignet dev = FakeSignet::create("correct horse");
		enable(dev, "correct horse");

		ScryptParams sp;
		Config c;
		QVERIFY(parseHashfn(dev.hashfn, sp, c));
		QVERIFY(c.required);
		QCOMPARE(c.slot, 2);
		QCOMPARE(c.padMode, (int)PAD_VARIABLE);

		LoginKeyBuilder b;
		QCOMPARE(runBuilder(b, dev, "correct horse"), (int)STATUS_OK);
		QCOMPARE(dev.login(b.takeKey()), (int)OKAY);
	}

	void passwordAloneNoLongerWorks()
	{
		FakeSignet dev = FakeSignet::create("correct horse");
		enable(dev, "correct horse");
		// What the old app (or any password-only code) would send.
		QByteArray pwOnly;
		passwordKey("correct horse", dev.hashfn, dev.salt, KEY_LEN, pwOnly);
		QVERIFY(!pwOnly.isEmpty());
		QCOMPARE(dev.login(pwOnly), (int)BAD_PASSWORD);
		// The original app's recipe check doesn't know recipe 2, so it
		// sends nothing at all (first byte is no longer 0 or 1).
		QVERIFY(dev.hashfn.at(0) != 0 && dev.hashfn.at(0) != 1);
	}

	void enrolDetectsFixedPadding()
	{
		{
			QMutexLocker l(&m_key->lock);
			m_key->padMode = PAD_FIXED64;
		}
		FakeSignet dev = FakeSignet::create("pw");
		enable(dev, "pw");
		ScryptParams sp;
		Config c;
		QVERIFY(parseHashfn(dev.hashfn, sp, c));
		QCOMPARE(c.padMode, (int)PAD_FIXED64);
		// Recovery must give the same answer in this mode too.
		LoginKeyBuilder b;
		QCOMPARE(runBuilder(b, dev, "pw", m_secret), (int)STATUS_OK);
		QCOMPARE(dev.login(b.takeKey()), (int)OKAY);
	}

	void enrolWithWrongSecretChangesNothing()
	{
		FakeSignet dev = FakeSignet::create("pw");
		QByteArray before = dev.hashfn;
		Rekey r;
		Rekey::Request req = enableRequest(dev, "pw");
		req.proofSecret = QByteArray(20, 0x42);
		QCOMPARE(runRekey(r, req), (int)STATUS_PROOF_MISMATCH);
		QVERIFY(r.takeNewKey().isEmpty());
		QCOMPARE(dev.hashfn, before);
	}

	void enrolWithBackupKey()
	{
		FakeSignet dev = FakeSignet::create("pw");
		Rekey r;
		Rekey::Request req = enableRequest(dev, "pw");
		req.proof = Rekey::PROOF_BACKUP_KEY;
		req.proofSecret.clear();
		// When asked, "swap" to a backup key: same secret, other serial.
		connect(&r, &Rekey::backupKeyNeeded, &r, [this]() {
			QMutexLocker l(&m_key->lock);
			m_key->serial = 7654321;
		});
		QCOMPARE(runRekey(r, req), (int)STATUS_OK);
		QCOMPARE(dev.changeMasterPassword(r.takeOldKey(), r.takeNewKey(), r.newHashfn(), r.newSalt()), (int)OKAY);
		LoginKeyBuilder b;
		QCOMPARE(runBuilder(b, dev, "pw"), (int)STATUS_OK); // backup key unlocks
		QCOMPARE(dev.login(b.takeKey()), (int)OKAY);
	}

	void enrolBackupMustBeAnotherKey()
	{
		FakeSignet dev = FakeSignet::create("pw");
		Rekey r;
		Rekey::Request req = enableRequest(dev, "pw");
		req.proof = Rekey::PROOF_BACKUP_KEY;
		QCOMPARE(runRekey(r, req), (int)STATUS_SAME_KEY); // same serial: same key
	}

	void enrolBackupWithDifferentSecretFails()
	{
		FakeSignet dev = FakeSignet::create("pw");
		Rekey r;
		Rekey::Request req = enableRequest(dev, "pw");
		req.proof = Rekey::PROOF_BACKUP_KEY;
		connect(&r, &Rekey::backupKeyNeeded, &r, [this]() {
			QMutexLocker l(&m_key->lock);
			m_key->serial = 999;
			m_key->secret = QByteArray(20, 0x11);
		});
		QCOMPARE(runRekey(r, req), (int)STATUS_PROOF_MISMATCH);
	}

	// ---- Refreshing the challenge (same password, same keys) ----

	Rekey::Request refreshRequest(const FakeSignet &dev, const QString &password)
	{
		Rekey::Request req;
		req.oldPassword = password;
		req.newPassword = password;
		req.oldHashfn = dev.hashfn;
		req.oldSalt = dev.salt;
		ScryptParams sp;
		Config c;
		parseHashfn(dev.hashfn, sp, c);
		req.newScrypt = sp;
		req.newRequired = true;
		req.newSlot = c.slot;
		req.knownPadMode = c.padMode;
		req.proof = Rekey::PROOF_NONE;
		req.keyLength = KEY_LEN;
		req.refresh = true;
		return req;
	}

	void refreshChangesChallengeAndKeepsEverythingElse()
	{
		FakeSignet dev = FakeSignet::create("pw");
		enable(dev, "pw");
		QByteArray oldSalt = dev.salt;
		QByteArray oldHashfn = dev.hashfn;
		QByteArray oldPk;
		passwordKey("pw", dev.hashfn, dev.salt, KEY_LEN, oldPk);
		QByteArray oldChallenge = challengeForPassword(oldSalt, oldPk);

		// What an attacker could have recorded before the refresh.
		LoginKeyBuilder before;
		QCOMPARE(runBuilder(before, dev, "pw"), (int)STATUS_OK);
		QByteArray oldLoginKey = before.takeKey();
		QByteArray oldAnswer = softwareResponse(m_secret, oldChallenge, PAD_VARIABLE);

		Rekey r;
		QCOMPARE(runRekey(r, refreshRequest(dev, "pw")), (int)STATUS_OK);
		QCOMPARE(dev.changeMasterPassword(r.takeOldKey(), r.takeNewKey(), r.newHashfn(), r.newSalt()), (int)OKAY);

		// New salt and challenge, same settings. (login() below also
		// checks the vault key inside is still the same one.)
		QVERIFY(dev.salt != oldSalt);
		QByteArray newPk;
		passwordKey("pw", dev.hashfn, dev.salt, KEY_LEN, newPk);
		QVERIFY(challengeForPassword(dev.salt, newPk) != oldChallenge);
		QCOMPARE(dev.hashfn, oldHashfn);

		// The same YubiKey still unlocks.
		LoginKeyBuilder b;
		QCOMPARE(runBuilder(b, dev, "pw"), (int)STATUS_OK);
		QCOMPARE(dev.login(b.takeKey()), (int)OKAY);

		// A backup YubiKey that took no part in the refresh unlocks too.
		{
			QMutexLocker l(&m_key->lock);
			m_key->serial = 7654321;
		}
		LoginKeyBuilder backup;
		QCOMPARE(runBuilder(backup, dev, "pw"), (int)STATUS_OK);
		QCOMPARE(dev.login(backup.takeKey()), (int)OKAY);

		// So does the recovery secret, with no YubiKey at all.
		LoginKeyBuilder rec;
		QCOMPARE(runBuilder(rec, dev, "pw", m_secret), (int)STATUS_OK);
		QCOMPARE(dev.login(rec.takeKey()), (int)OKAY);

		// What was recorded before no longer works: neither the old login
		// key, nor the password plus the old answer.
		QCOMPARE(dev.login(oldLoginKey), (int)BAD_PASSWORD);
		QByteArray pwKey;
		passwordKey("pw", dev.hashfn, dev.salt, KEY_LEN, pwKey);
		QCOMPARE(dev.login(combine(pwKey, oldAnswer, KEY_LEN)), (int)BAD_PASSWORD);
	}

	void refreshAfterUnlockNeedsOneTouch()
	{
		FakeSignet dev = FakeSignet::create("pw");
		enable(dev, "pw");
		LoginKeyBuilder unlock;
		QCOMPARE(runBuilder(unlock, dev, "pw"), (int)STATUS_OK);
		QByteArray loginKey = unlock.takeKey();
		QCOMPARE(dev.login(loginKey), (int)OKAY);

		m_key->calls.storeRelease(0);
		Rekey r;
		Rekey::Request req = refreshRequest(dev, "pw");
		req.oldPassword.clear(); // not needed: the login key is known
		req.oldKey = loginKey;
		QCOMPARE(runRekey(r, req), (int)STATUS_OK);
		QCOMPARE(m_key->calls.loadAcquire(), 1); // only the new challenge
		QCOMPARE(dev.changeMasterPassword(r.takeOldKey(), r.takeNewKey(), r.newHashfn(), r.newSalt()), (int)OKAY);

		LoginKeyBuilder b;
		QCOMPARE(runBuilder(b, dev, "pw"), (int)STATUS_OK);
		QCOMPARE(dev.login(b.takeKey()), (int)OKAY);
	}

	void refreshWithWrongOldKeyChangesNothing()
	{
		FakeSignet dev = FakeSignet::create("pw");
		enable(dev, "pw");
		QByteArray salt = dev.salt;
		Rekey r;
		Rekey::Request req = refreshRequest(dev, "pw");
		req.oldKey = randomBytes(KEY_LEN);
		QCOMPARE(runRekey(r, req), (int)STATUS_OK);
		// The Signet checks the old key and refuses.
		QCOMPARE(dev.changeMasterPassword(r.takeOldKey(), r.takeNewKey(), r.newHashfn(), r.newSalt()), (int)BAD_PASSWORD);
		QCOMPARE(dev.salt, salt);
		LoginKeyBuilder b;
		QCOMPARE(runBuilder(b, dev, "pw"), (int)STATUS_OK);
		QCOMPARE(dev.login(b.takeKey()), (int)OKAY);
	}

	void refreshRefusesOldKeyOfWrongLength()
	{
		FakeSignet dev = FakeSignet::create("pw");
		enable(dev, "pw");
		Rekey r;
		Rekey::Request req = refreshRequest(dev, "pw");
		req.oldKey = randomBytes(16);
		QCOMPARE(runRekey(r, req), (int)STATUS_ERROR);
	}

	void refreshChecksBackupKey()
	{
		FakeSignet dev = FakeSignet::create("pw");
		enable(dev, "pw");
		Rekey r;
		Rekey::Request req = refreshRequest(dev, "pw");
		req.proof = Rekey::PROOF_BACKUP_KEY;
		connect(&r, &Rekey::backupKeyNeeded, &r, [this]() {
			QMutexLocker l(&m_key->lock);
			m_key->serial = 7654321;
		});
		QCOMPARE(runRekey(r, req), (int)STATUS_OK);
		QCOMPARE(dev.changeMasterPassword(r.takeOldKey(), r.takeNewKey(), r.newHashfn(), r.newSalt()), (int)OKAY);
	}

	void refreshStopsIfBackupKeyDiffers()
	{
		FakeSignet dev = FakeSignet::create("pw");
		enable(dev, "pw");
		Rekey r;
		Rekey::Request req = refreshRequest(dev, "pw");
		req.proof = Rekey::PROOF_BACKUP_KEY;
		connect(&r, &Rekey::backupKeyNeeded, &r, [this]() {
			QMutexLocker l(&m_key->lock);
			m_key->serial = 999;
			m_key->secret = QByteArray(20, 0x11);
		});
		QCOMPARE(runRekey(r, req), (int)STATUS_PROOF_MISMATCH);
		QVERIFY(r.takeNewKey().isEmpty());
		QVERIFY(r.takeOldKey().isEmpty());
	}

	void enrolRefusesSlotWithoutTouch()
	{
		{
			QMutexLocker l(&m_key->lock);
			m_key->delayMs = 0; // answers instantly: no touch needed
		}
		FakeSignet dev = FakeSignet::create("pw");
		Rekey r;
		QCOMPARE(runRekey(r, enableRequest(dev, "pw")), (int)STATUS_TOUCH_NOT_REQUIRED);
	}

	void enrolSurvivesFingerStillOnKey()
	{
		// The first answer of each touch comes back at once, as if the
		// finger was still on the key. One retry each, then it works.
		{
			QMutexLocker l(&m_key->lock);
			m_key->fastAnswers = 1;
		}
		FakeSignet dev = FakeSignet::create("pw");
		Rekey r;
		QCOMPARE(runRekey(r, enableRequest(dev, "pw")), (int)STATUS_OK);
		QCOMPARE(m_key->calls.loadAcquire(), 3); // fast + retry, then the padding check
	}

	void fastAnswerAfterBlinkingIsAccepted()
	{
		// The key said it was waiting for a touch, so speed doesn't matter.
		FakeSignet dev = FakeSignet::create("pw");
		enable(dev, "pw");
		{
			QMutexLocker l(&m_key->lock);
			m_key->delayMs = 0;
			m_key->reportsWait = true;
		}
		m_key->calls.storeRelease(0);
		LoginKeyBuilder b;
		QCOMPARE(runBuilder(b, dev, "pw"), (int)STATUS_OK);
		QCOMPARE(m_key->calls.loadAcquire(), 1);
	}

	void unlockRetriesOnceAfterQuickAnswer()
	{
		FakeSignet dev = FakeSignet::create("pw");
		enable(dev, "pw");
		{
			QMutexLocker l(&m_key->lock);
			m_key->fastAnswers = 1;
		}
		m_key->calls.storeRelease(0);
		LoginKeyBuilder b;
		QSignalSpy again(&b, SIGNAL(touchAgain(int)));
		QSignalSpy needed(&b, SIGNAL(touchNeeded(int)));
		QCOMPARE(runBuilder(b, dev, "pw"), (int)STATUS_OK);
		QCOMPARE(m_key->calls.loadAcquire(), 2);
		QCOMPARE(again.count(), 1);
		QCOMPARE(needed.count(), 1); // the same prompt stays up
		QCOMPARE(dev.login(b.takeKey()), (int)OKAY);
	}

	void enrolNeedsCorrectPasswordFirst()
	{
		FakeSignet dev = FakeSignet::create("pw");
		Rekey r;
		Rekey::Request req = enableRequest(dev, "wrong");
		req.newPassword = "wrong";
		QCOMPARE(runRekey(r, req), (int)STATUS_OK); // the app can't know yet...
		// ...but the Signet refuses, so nothing changes.
		QCOMPARE(dev.changeMasterPassword(r.takeOldKey(), r.takeNewKey(), r.newHashfn(), r.newSalt()),
			 (int)BAD_PASSWORD);
		QVERIFY(dev.hashfn.at(0) == 1);
	}

	void newKeyWithoutProofIsRejected()
	{
		FakeSignet dev = FakeSignet::create("pw");
		Rekey r;
		Rekey::Request req = enableRequest(dev, "pw");
		req.proof = Rekey::PROOF_NONE;
		QCOMPARE(runRekey(r, req), (int)STATUS_ERROR);
	}

	// ---- Unlocking ----

	void wrongPasswordFails()
	{
		FakeSignet dev = FakeSignet::create("pw");
		enable(dev, "pw");
		LoginKeyBuilder b;
		QCOMPARE(runBuilder(b, dev, "not it"), (int)STATUS_OK);
		QCOMPARE(dev.login(b.takeKey()), (int)BAD_PASSWORD);
	}

	void wrongYubiKeyFails()
	{
		FakeSignet dev = FakeSignet::create("pw");
		enable(dev, "pw");
		{
			QMutexLocker l(&m_key->lock);
			m_key->secret = QByteArray(20, 0x77); // someone else's key
		}
		LoginKeyBuilder b;
		QCOMPARE(runBuilder(b, dev, "pw"), (int)STATUS_OK);
		QCOMPARE(dev.login(b.takeKey()), (int)BAD_PASSWORD);
	}

	void missingOrUnsupportedKeyIsReported_data()
	{
		QTest::addColumn<int>("status");
		QTest::newRow("no key") << (int)STATUS_NO_KEY;
		QTest::newRow("two keys") << (int)STATUS_MULTIPLE_KEYS;
		QTest::newRow("slot not set up") << (int)STATUS_SLOT_NOT_CONFIGURED;
		QTest::newRow("not touched in time") << (int)STATUS_TOUCH_TIMEOUT;
		QTest::newRow("no smart-card service") << (int)STATUS_NO_SMARTCARD_SERVICE;
	}

	void missingOrUnsupportedKeyIsReported()
	{
		QFETCH(int, status);
		FakeSignet dev = FakeSignet::create("pw");
		enable(dev, "pw");
		{
			QMutexLocker l(&m_key->lock);
			m_key->forced = (Status)status;
		}
		LoginKeyBuilder b;
		QCOMPARE(runBuilder(b, dev, "pw"), status);
		QVERIFY(b.takeKey().isEmpty()); // nothing to send: no password-only fallback
		QVERIFY(!statusMessage((Status)status, 2).isEmpty());
	}

	void slotChangedToNoTouchIsRefused()
	{
		FakeSignet dev = FakeSignet::create("pw");
		enable(dev, "pw");
		{
			QMutexLocker l(&m_key->lock);
			m_key->delayMs = 0;
		}
		m_key->calls.storeRelease(0);
		LoginKeyBuilder b;
		QCOMPARE(runBuilder(b, dev, "pw"), (int)STATUS_TOUCH_NOT_REQUIRED);
		QVERIFY(b.takeKey().isEmpty());
		QCOMPARE(m_key->calls.loadAcquire(), 2); // asked once more before refusing
	}

	void canceledTouch()
	{
		FakeSignet dev = FakeSignet::create("pw");
		enable(dev, "pw");
		{
			QMutexLocker l(&m_key->lock);
			m_key->block = true;
		}
		LoginKeyBuilder b;
		QSignalSpy touch(&b, SIGNAL(touchNeeded(int)));
		QSignalSpy done(&b, SIGNAL(finished(int)));
		b.start("pw", dev.hashfn, dev.salt, KEY_LEN);
		QVERIFY(touch.wait(10000));            // the app asks for a touch
		QCOMPARE(touch.first().first().toInt(), 2);
		b.cancel();                            // user presses Cancel
		QCOMPARE(done.count(), 1);
		QCOMPARE(done.first().first().toInt(), (int)STATUS_CANCELED);
		QVERIFY(!b.busy());
		// The key is touched after all: the late answer must be ignored.
		m_key->released.release();
		QTest::qWait(300);
		QCOMPARE(done.count(), 1);
		QVERIFY(b.takeKey().isEmpty());
		{
			QMutexLocker l(&m_key->lock);
			m_key->block = false;
		}
	}

	void canceledTouchDuringEnrolmentChangesNothing()
	{
		FakeSignet dev = FakeSignet::create("pw");
		QByteArray before = dev.hashfn;
		{
			QMutexLocker l(&m_key->lock);
			m_key->block = true;
		}
		Rekey r;
		QSignalSpy touch(r.builder(), SIGNAL(touchNeeded(int)));
		QSignalSpy done(&r, SIGNAL(finished(int)));
		r.start(enableRequest(dev, "pw"));
		QVERIFY(touch.wait(10000));
		r.builder()->cancel(); // what the touch prompt's Cancel button does
		QCOMPARE(done.count(), 1);
		QCOMPARE(done.first().first().toInt(), (int)STATUS_CANCELED);
		QVERIFY(r.takeNewKey().isEmpty());
		QVERIFY(r.takeOldKey().isEmpty());
		QCOMPARE(dev.hashfn, before);
		m_key->released.release();
		QTest::qWait(300);
		QCOMPARE(done.count(), 1);
		{
			QMutexLocker l(&m_key->lock);
			m_key->block = false;
		}
	}

	// ---- Recovery ----

	void recoverWithSecretWithoutKey()
	{
		FakeSignet dev = FakeSignet::create("pw");
		enable(dev, "pw");
		{
			QMutexLocker l(&m_key->lock);
			m_key->forced = STATUS_NO_KEY; // key lost
		}
		int before = m_key->calls.loadAcquire();
		LoginKeyBuilder b;
		QCOMPARE(runBuilder(b, dev, "pw", m_secret), (int)STATUS_OK);
		QCOMPARE(m_key->calls.loadAcquire(), before); // the YubiKey wasn't used
		QCOMPARE(dev.login(b.takeKey()), (int)OKAY);
	}

	void recoverWithWrongSecretFails()
	{
		FakeSignet dev = FakeSignet::create("pw");
		enable(dev, "pw");
		LoginKeyBuilder b;
		QCOMPARE(runBuilder(b, dev, "pw", QByteArray(20, 0x33)), (int)STATUS_OK);
		QCOMPARE(dev.login(b.takeKey()), (int)BAD_PASSWORD);
	}

	void recoverThenReplaceKey()
	{
		FakeSignet dev = FakeSignet::create("pw");
		enable(dev, "pw");
		// Old key lost. Program a new YubiKey (new secret) and switch to
		// it, proving the old one with the recovery secret.
		QByteArray newSecret = QByteArray::fromHex("ffeeddccbbaa99887766554433221100ffeeddcc");
		{
			QMutexLocker l(&m_key->lock);
			m_key->secret = newSecret;
			m_key->serial = 42;
		}
		Rekey r;
		Rekey::Request req = enableRequest(dev, "pw");
		req.oldHashfn = dev.hashfn;
		req.oldSalt = dev.salt;
		req.oldRecoverySecret = m_secret;
		req.proofSecret = newSecret;
		QCOMPARE(runRekey(r, req), (int)STATUS_OK);
		QCOMPARE(dev.changeMasterPassword(r.takeOldKey(), r.takeNewKey(), r.newHashfn(), r.newSalt()), (int)OKAY);

		LoginKeyBuilder b;
		QCOMPARE(runBuilder(b, dev, "pw"), (int)STATUS_OK);
		QCOMPARE(dev.login(b.takeKey()), (int)OKAY);
		// The old secret no longer opens it.
		QCOMPARE(runBuilder(b, dev, "pw", m_secret), (int)STATUS_OK);
		QCOMPARE(dev.login(b.takeKey()), (int)BAD_PASSWORD);
	}

	// ---- Turning off, changing the password ----

	void disableBackToPasswordOnly()
	{
		FakeSignet dev = FakeSignet::create("pw");
		enable(dev, "pw");
		Rekey r;
		Rekey::Request req;
		req.oldPassword = "pw";
		req.newPassword = "pw";
		req.oldHashfn = dev.hashfn;
		req.oldSalt = dev.salt;
		ScryptParams sp;
		Config c;
		parseHashfn(dev.hashfn, sp, c);
		req.newScrypt = sp;
		req.newRequired = false;
		req.keyLength = KEY_LEN;
		QCOMPARE(runRekey(r, req), (int)STATUS_OK);
		QCOMPARE(dev.changeMasterPassword(r.takeOldKey(), r.takeNewKey(), r.newHashfn(), r.newSalt()), (int)OKAY);
		QCOMPARE((int)dev.hashfn.at(0), 1);

		QByteArray pwOnly;
		passwordKey("pw", dev.hashfn, dev.salt, KEY_LEN, pwOnly);
		QCOMPARE(dev.login(pwOnly), (int)OKAY);
	}

	void changePasswordKeepsKey()
	{
		FakeSignet dev = FakeSignet::create("old pw");
		enable(dev, "old pw");
		ScryptParams sp;
		Config c;
		parseHashfn(dev.hashfn, sp, c);
		QByteArray oldSalt = dev.salt;

		Rekey r;
		Rekey::Request req;
		req.oldPassword = "old pw";
		req.newPassword = "new pw";
		req.oldHashfn = dev.hashfn;
		req.oldSalt = dev.salt;
		req.newScrypt = sp;
		req.newRequired = true;
		req.newSlot = c.slot;
		req.knownPadMode = c.padMode;
		req.proof = Rekey::PROOF_NONE;
		req.keyLength = KEY_LEN;
		QCOMPARE(runRekey(r, req), (int)STATUS_OK);
		QCOMPARE(dev.changeMasterPassword(r.takeOldKey(), r.takeNewKey(), r.newHashfn(), r.newSalt()), (int)OKAY);
		QVERIFY(dev.salt != oldSalt); // fresh salt, so a fresh challenge

		LoginKeyBuilder b;
		QCOMPARE(runBuilder(b, dev, "new pw"), (int)STATUS_OK);
		QCOMPARE(dev.login(b.takeKey()), (int)OKAY);
		QCOMPARE(runBuilder(b, dev, "new pw", m_secret), (int)STATUS_OK); // recovery still works
		QCOMPARE(dev.login(b.takeKey()), (int)OKAY);
		QCOMPARE(runBuilder(b, dev, "old pw"), (int)STATUS_OK);
		QCOMPARE(dev.login(b.takeKey()), (int)BAD_PASSWORD);
	}

	// ---- Damage ----

	void damagedDeviceSettingsSendNothing()
	{
		FakeSignet dev = FakeSignet::create("pw");
		enable(dev, "pw");
		dev.hashfn[6] = 9; // corrupted
		int before = m_key->calls.loadAcquire();
		LoginKeyBuilder b;
		QCOMPARE(runBuilder(b, dev, "pw"), (int)STATUS_BAD_SETTINGS);
		QVERIFY(b.takeKey().isEmpty());
		QCOMPARE(m_key->calls.loadAcquire(), before);
	}

	void damagedVaultIsNotOpened()
	{
		FakeSignet dev = FakeSignet::create("pw");
		enable(dev, "pw");
		dev.authRandCt[3] = (char)(dev.authRandCt.at(3) ^ 0x10); // corrupted on the device
		LoginKeyBuilder b;
		QCOMPARE(runBuilder(b, dev, "pw"), (int)STATUS_OK);
		QCOMPARE(dev.login(b.takeKey()), (int)BAD_PASSWORD);
	}

	// ---- The real driver, with no YubiKey plugged in ----

	void realDriverWithoutHardware()
	{
		// Build machines have no YubiKey (and Linux ones may have no
		// smart-card service). The real driver must say so calmly.
		PcscYubiKey real;
		QByteArray response;
		quint32 serial = 99;
		Status s = real.challengeResponse(2, challengeForSalt(randomBytes(32)), response, &serial);
		qInfo("Real driver said: %d", (int)s);
		QVERIFY2(s == STATUS_NO_KEY || s == STATUS_NO_SMARTCARD_SERVICE,
			 qPrintable(QString("unexpected status %1").arg((int)s)));
		QVERIFY(response.isEmpty());
		QCOMPARE(serial, 0u);
		QCOMPARE(real.challengeResponse(3, QByteArray(64, 0), response), STATUS_ERROR); // no slot 3

		HidYubiKey hid;
		QCOMPARE(hid.challengeResponse(2, challengeForSalt(randomBytes(32)), response, &serial), STATUS_NO_KEY);
		YubiKeyDriver driver;
		s = driver.challengeResponse(2, challengeForSalt(randomBytes(32)), response, &serial);
		QVERIFY2(s == STATUS_NO_KEY || s == STATUS_NO_SMARTCARD_SERVICE,
			 qPrintable(QString("unexpected status %1").arg((int)s)));
	}

	// ---- The keyboard (HID) connection, with a simulated YubiKey ----

	void hidCrcResidual()
	{
		QByteArray d("123456789");
		QCOMPARE((int)otpCrc((const unsigned char *)d.constData(), d.size()), 0x6f91); // ~X-25 check value
		quint16 c = (quint16)~otpCrc((const unsigned char *)d.constData(), d.size());
		d.append((char)(c & 0xff)).append((char)(c >> 8));
		QCOMPARE((int)otpCrc((const unsigned char *)d.constData(), d.size()), (int)OTP_CRC_RESIDUAL);
	}

	void hidChallengeWaitsForTouch()
	{
		SimHidKey key;
		key.touchPolls = 20;
		QByteArray challenge = challengeForSalt(randomBytes(32));
		QByteArray answer;
		bool touched = false;
		QCOMPARE(otpHidCommand(key, OTP_CMD_CHAL_HMAC1, challenge, RESPONSE_SIZE, answer, nullptr, &touched),
			 STATUS_OK);
		QVERIFY(touched);
		QCOMPARE(key.badFrames, 0);
		QCOMPARE((int)key.lastCmd, (int)OTP_CMD_CHAL_HMAC1);
		QCOMPARE(key.lastPayload, challenge);
		QCOMPARE(answer, softwareResponse(key.secret, challenge, PAD_VARIABLE));
	}

	void hidSerial()
	{
		SimHidKey key;
		QByteArray answer;
		QCOMPARE(otpHidCommand(key, OTP_CMD_DEVICE_SERIAL, QByteArray(), 4, answer, nullptr), STATUS_OK);
		QCOMPARE(answer, QByteArray::fromHex("00a1b2c3"));
	}

	void hidTouchTimeout()
	{
		SimHidKey key;
		key.neverTouched = true;
		QByteArray answer;
		QCOMPARE(otpHidCommand(key, OTP_CMD_CHAL_HMAC2, challengeForSalt(randomBytes(32)),
				       RESPONSE_SIZE, answer, nullptr), STATUS_TOUCH_TIMEOUT);
		QVERIFY(answer.isEmpty());
	}

	void hidSlotNotConfigured()
	{
		SimHidKey key;
		key.noData = true;
		key.touchPolls = 0;
		QByteArray answer;
		QCOMPARE(otpHidCommand(key, OTP_CMD_CHAL_HMAC2, challengeForSalt(randomBytes(32)),
				       RESPONSE_SIZE, answer, nullptr), STATUS_SLOT_NOT_CONFIGURED);
	}

	void hidCorruptAnswerRejected()
	{
		SimHidKey key;
		key.corruptAnswer = true;
		QByteArray answer;
		QCOMPARE(otpHidCommand(key, OTP_CMD_CHAL_HMAC2, challengeForSalt(randomBytes(32)),
				       RESPONSE_SIZE, answer, nullptr), STATUS_ERROR);
		QVERIFY(answer.isEmpty());
	}

	void hidCancelStopsBlinking()
	{
		SimHidKey key;
		key.neverTouched = true;
		key.touchPolls = 1000000;
		QAtomicInt cancel(1);
		QByteArray answer;
		QCOMPARE(otpHidCommand(key, OTP_CMD_CHAL_HMAC2, challengeForSalt(randomBytes(32)),
				       RESPONSE_SIZE, answer, &cancel), STATUS_CANCELED);
		QVERIFY(key.resets >= 1); // told the key to stop waiting
	}

	// ---- Known answers ----
	// Fixed inputs and the exact bytes they must give. The expected values
	// were computed independently (Python's hashlib/hmac, following the
	// recipe in YUBIKEY.md). The test program is built twice: with the
	// desktop's libgcrypt, and with HWKEY_QT_CRYPTO (Qt's HMAC, which the
	// Android app uses). Both must give these bytes, so a Signet set up on
	// a computer unlocks on the phone and the other way round.

	void knownAnswers()
	{
		const QString password = QString::fromUtf8("correct horse battery staple \xc3\xbc");
		QByteArray salt;
		for (int i = 0; i < 32; i++) {
			salt.append((char)i);
		}
		const QByteArray secret = QByteArray::fromHex("0123456789abcdef0123456789abcdef01234567");
		ScryptParams p;
		p.log2N = 15;
		p.r = 8;
		p.p = 1;
		Config c;
		c.required = true;
		c.slot = 2;
		c.padMode = PAD_VARIABLE;
		QByteArray hashfn = buildHashfn(p, c);
		QCOMPARE(hexOf(hashfn), QString("020f0800010201020000000000000000"));
		c.challenge = CHALLENGE_FROM_SALT;
		QByteArray oldHashfn = buildHashfn(p, c);
		QCOMPARE(hexOf(oldHashfn), QString("020f0800010201010000000000000000"));

		QByteArray pk;
		passwordKey(password, hashfn, salt, KEY_LEN, pk);
		QCOMPARE(hexOf(pk), QString("43b1f465fa41f0a6ec7c15a6f48994bb8eee996aabf5a3b9602fdf76f18616fb"));

		// The older recipe (Signets set up before 1.0 Beta 1): the
		// challenge comes from the salt alone.
		QByteArray ch = challengeForSalt(salt);
		QCOMPARE(hexOf(ch), QString("5e84d8b57590c730f7eedc96810d3b90e3855277dc90970c8e34bdbe3211133a"
					    "0000000000000000000000000000000000000000000000000000000000000000"));
		QByteArray rv = softwareResponse(secret, ch, PAD_VARIABLE);
		QByteArray rf = softwareResponse(secret, ch, PAD_FIXED64);
		QCOMPARE(hexOf(rv), QString("38b531682ee9636008cdac6adc110050012e2332"));
		QCOMPARE(hexOf(rf), QString("22790ec91a1a548251df0722f1e21021c133c232"));
		QCOMPARE(hexOf(combine(pk, rv, KEY_LEN)),
			 QString("cbcabc5aaa5fb4a8df15adf964fbf582fe84151b3e58421bcba03f1682cd6730"));
		QCOMPARE(hexOf(combine(pk, rf, KEY_LEN)),
			 QString("893e6cd62f45227a6292600902ffe30f4f2f84436c317344e25950dc79ad79cd"));

		// The newer recipe: the challenge comes from the salt and the
		// scrambled password.
		QByteArray ch2 = challengeForPassword(salt, pk);
		QCOMPARE(hexOf(ch2), QString("ff08904b15a87eb1f158b73d75917c8976b965931cbaba8ab9a6533314a4b74f"
					     "0000000000000000000000000000000000000000000000000000000000000000"));
		QByteArray rv2 = softwareResponse(secret, ch2, PAD_VARIABLE);
		QByteArray rf2 = softwareResponse(secret, ch2, PAD_FIXED64);
		QCOMPARE(hexOf(rv2), QString("7f909315e08b33ad5c6b81dd740db7ed8f469a19"));
		QCOMPARE(hexOf(rf2), QString("06ed368a79a2e108bcb7d03b868403ca39924972"));
		QCOMPARE(hexOf(combine(pk, rv2, KEY_LEN)),
			 QString("f2bee984b0027285d5e5433fc63de021ee99ad96867fa0c93500064e1edc586e"));
		QCOMPARE(hexOf(combine(pk, rf2, KEY_LEN)),
			 QString("4da6631248c68fb6d64ed8710292bfe2812522c310b06473c767bd3383f9bc8a"));

		// The whole unlock path (as the login screen runs it) with a
		// YubiKey holding that secret gives the same login keys, for
		// both recipes.
		const struct {
			QByteArray hashfn;
			const char *key;
		} cases[] = {
			{oldHashfn, "cbcabc5aaa5fb4a8df15adf964fbf582fe84151b3e58421bcba03f1682cd6730"},
			{hashfn, "f2bee984b0027285d5e5433fc63de021ee99ad96867fa0c93500064e1edc586e"},
		};
		for (const auto &k : cases) {
			LoginKeyBuilder b;
			QSignalSpy done(&b, SIGNAL(finished(int)));
			b.start(password, k.hashfn, salt, KEY_LEN);
			QVERIFY(done.wait(20000));
			QCOMPARE(done.first().first().toInt(), (int)STATUS_OK);
			QCOMPARE(hexOf(b.takeKey()), QString(k.key));

			// And so does the recovery secret.
			LoginKeyBuilder r;
			QSignalSpy rdone(&r, SIGNAL(finished(int)));
			r.start(password, k.hashfn, salt, KEY_LEN, secret);
			QVERIFY(rdone.wait(20000));
			QCOMPARE(rdone.first().first().toInt(), (int)STATUS_OK);
			QCOMPARE(hexOf(r.takeKey()), QString(k.key));
		}
	}

	// ---- The smart-card (NFC) commands, with a simulated YubiKey ----

	void apduChallenge()
	{
		SimCard card;
		QByteArray challenge = challengeForSalt(randomBytes(32));
		QByteArray answer;
		quint32 serial = 0;
		QCOMPARE(otpApduChallenge(card, 2, challenge, answer, &serial), STATUS_OK);
		QCOMPARE(answer, softwareResponse(card.secret, challenge, PAD_VARIABLE));
		QCOMPARE(serial, (quint32)0x00a1b2c3);
		// Exactly the desktop smart-card driver's commands.
		QCOMPARE(card.sent.size(), 3);
		QCOMPARE(card.sent.at(0), QByteArray::fromHex("00a4040007a0000005272001"));
		QCOMPARE(card.sent.at(1), QByteArray::fromHex("0001100004"));
		QCOMPARE(card.sent.at(2), QByteArray::fromHex("0001380040") + challenge);
	}

	void apduSlot1AndChunkedAnswer()
	{
		SimCard card;
		card.slot = 1;
		card.chunked = true;
		QByteArray challenge = challengeForSalt(randomBytes(32));
		QByteArray answer;
		QCOMPARE(otpApduChallenge(card, 1, challenge, answer, nullptr), STATUS_OK);
		QCOMPARE(answer, softwareResponse(card.secret, challenge, PAD_VARIABLE));
		QCOMPARE(card.sent.at(1), QByteArray::fromHex("0001300040") + challenge);
		QCOMPARE(card.sent.last(), QByteArray::fromHex("00c000000c"));
	}

	void apduNotAYubiKey()
	{
		SimCard card;
		card.isYubiKey = false;
		QByteArray answer;
		QCOMPARE(otpApduChallenge(card, 2, challengeForSalt(randomBytes(32)), answer, nullptr), STATUS_NO_KEY);
		QVERIFY(answer.isEmpty());
		QCOMPARE(card.sent.size(), 1); // nothing sent after the select
	}

	void apduEmptySlot()
	{
		SimCard card;
		card.slot = 1;
		QByteArray answer;
		QCOMPARE(otpApduChallenge(card, 2, challengeForSalt(randomBytes(32)), answer, nullptr),
			 STATUS_SLOT_NOT_CONFIGURED);
		QVERIFY(answer.isEmpty());
	}

	void apduKeyTakenAway()
	{
		for (int n = 0; n < 3; n++) {
			SimCard card;
			card.loseAfter = n;
			QByteArray answer;
			quint32 serial = 0;
			QCOMPARE(otpApduChallenge(card, 2, challengeForSalt(randomBytes(32)), answer, &serial),
				 STATUS_ERROR);
			QVERIFY(answer.isEmpty());
		}
	}

	// ---- Offline ----

	void worksOffline()
	{
		// This test program is built without Qt's network module (see the
		// #error at the top), and the YubiKey talks over USB through the
		// local smart-card service. The full set-up and unlock below runs
		// with nothing but local code.
		FakeSignet dev = FakeSignet::create("pw");
		enable(dev, "pw");
		LoginKeyBuilder b;
		QCOMPARE(runBuilder(b, dev, "pw"), (int)STATUS_OK);
		QCOMPARE(dev.login(b.takeKey()), (int)OKAY);
	}

	// ---- Remembering how each Signet unlocks (fix A6) ----

	static UnlockMemory::Signet seen(const QByteArray &salt, bool yubiKey, unsigned log2N,
					 int challenge = CHALLENGE_FROM_PASSWORD)
	{
		ScryptParams p;
		p.log2N = log2N;
		p.r = 8;
		p.p = 1;
		Config c;
		c.required = yubiKey;
		c.slot = 2;
		c.padMode = PAD_VARIABLE;
		c.challenge = challenge;
		UnlockMemory::Signet s;
		bool ok = UnlockMemory::describe(buildHashfn(p, c), salt, &s);
		Q_ASSERT(ok);
		Q_UNUSED(ok);
		return s;
	}

	void unlockMemoryLearnsFirst()
	{
		QList<UnlockMemory::Signet> known;
		QVERIFY(UnlockMemory::weakerReasons(known, seen(randomBytes(32), false, 15)).isEmpty());
	}

	void unlockMemoryWarnsWhenTheSameSignetAsksForLess()
	{
		QByteArray salt = randomBytes(32);
		QList<UnlockMemory::Signet> known;
		UnlockMemory::remember(known, seen(salt, true, 17));
		QVERIFY(UnlockMemory::weakerReasons(known, seen(salt, true, 17)).isEmpty());
		QVERIFY(UnlockMemory::weakerReasons(known, seen(salt, true, 18)).isEmpty());
		QCOMPARE(UnlockMemory::weakerReasons(known, seen(salt, false, 17)).size(), 1);
		QCOMPARE(UnlockMemory::weakerReasons(known, seen(salt, true, 15)).size(), 1);
		QCOMPARE(UnlockMemory::weakerReasons(known, seen(salt, true, 17, CHALLENGE_FROM_SALT)).size(), 1);
		QCOMPARE(UnlockMemory::weakerReasons(known, seen(salt, false, 15)).size(), 2);
	}

	void unlockMemoryKnowsARestoredSpare()
	{
		// A backup carries the salt, so a spare Signet restored from it
		// is recognised, even after config.json was deleted and the main
		// Signet unlocked once.
		QByteArray salt = randomBytes(32);
		QList<UnlockMemory::Signet> known;
		UnlockMemory::remember(known, seen(salt, true, 17));
		QVERIFY(UnlockMemory::weakerReasons(known, seen(salt, true, 17)).isEmpty());
	}

	void unlockMemoryChecksANewSaltAgainstTheStrongest()
	{
		QList<UnlockMemory::Signet> known;
		UnlockMemory::remember(known, seen(randomBytes(32), true, 16));
		UnlockMemory::remember(known, seen(randomBytes(32), false, 17));
		// A new salt (a refresh on the phone, or a swapped Signet).
		QVERIFY(UnlockMemory::weakerReasons(known, seen(randomBytes(32), true, 17)).isEmpty());
		QCOMPARE(UnlockMemory::weakerReasons(known, seen(randomBytes(32), false, 17)).size(), 1);
		QCOMPARE(UnlockMemory::weakerReasons(known, seen(randomBytes(32), true, 16)).size(), 1);
	}

	void unlockMemoryFollowsChangesMadeHere()
	{
		// Turning the YubiKey off in this app replaces the old note, so
		// the next unlock doesn't warn.
		QByteArray oldSalt = randomBytes(32);
		QByteArray newSalt = randomBytes(32);
		QList<UnlockMemory::Signet> known;
		UnlockMemory::Signet before = seen(oldSalt, true, 17);
		UnlockMemory::remember(known, before);
		UnlockMemory::remember(known, seen(newSalt, false, 17), before.id);
		QCOMPARE(known.size(), 1);
		QVERIFY(UnlockMemory::weakerReasons(known, seen(newSalt, false, 17)).isEmpty());
		QVERIFY(UnlockMemory::weakerReasons(known, seen(randomBytes(32), false, 17)).isEmpty());
	}

	void unlockMemoryRoundTrip()
	{
		QList<UnlockMemory::Signet> known;
		for (int i = 0; i < 20; i++) {
			UnlockMemory::remember(known, seen(randomBytes(32), i % 2 == 0, 15 + i % 4));
		}
		QCOMPARE(known.size(), 16);
		QList<UnlockMemory::Signet> back = UnlockMemory::fromJson(UnlockMemory::toJson(known));
		QCOMPARE(back.size(), known.size());
		for (int i = 0; i < known.size(); i++) {
			QCOMPARE(back.at(i).id, known.at(i).id);
			QCOMPARE(back.at(i).yubiKey, known.at(i).yubiKey);
			QCOMPARE(back.at(i).log2N, known.at(i).log2N);
			QCOMPARE(back.at(i).challenge, known.at(i).challenge);
		}
		// The note holds no salt, only a short fingerprint of it.
		QCOMPARE(known.first().id.size(), 16);
	}

	// ---- Sealed backups (fix A1) ----

	void sealX25519KnownAnswers()
	{
		// RFC 7748, section 6.1.
		QByteArray a = QByteArray::fromHex("77076d0a7318a57d3c16c17251b26645df4c2f87ebc0992ab177fba51db92c2a");
		QByteArray b = QByteArray::fromHex("5dab087e624a8a4b79e17f8b83800ee66f3bb1292618b6fd1c2f8b27ff88e0eb");
		// The padlock starts with the X25519 public key.
		QCOMPARE(BackupSeal::padlockFor(a).left(32).toHex(),
			 QByteArray("8520f0098930a754748b7ddcb43ef75a0dbf3a0d26381af4eba4a98eaa9b4e6a"));
		QCOMPARE(BackupSeal::padlockFor(b).left(32).toHex(),
			 QByteArray("de9edb7d7b7dc1b4d35b61c2ece435373f8343c85b78674dadfc7e146f882b4f"));
	}

	// ML-KEM-1024 is the final FIPS 203, as NIST tests it.
	void sealMlKem1024NistVectors()
	{
		auto sha = [](const QByteArray &b) {
			return QCryptographicHash::hash(b, QCryptographicHash::Sha256).toHex();
		};
		for (const Mlkem1024Vectors::KeyGen &t : Mlkem1024Vectors::keyGen) {
			QByteArray seed = QByteArray::fromHex(QByteArray(t.d) + QByteArray(t.z));
			QByteArray ek(MLKEM1024_PUBLICKEYBYTES, 0), dk(MLKEM1024_SECRETKEYBYTES, 0);
			QCOMPARE(signet_mlkem1024_keypair_derand((uint8_t *)ek.data(), (uint8_t *)dk.data(),
								 (const uint8_t *)seed.constData()), 0);
			QVERIFY2(sha(ek) == QByteArray(t.ekSha256), qPrintable(QString::number(t.tcId)));
			QVERIFY2(sha(dk) == QByteArray(t.dkSha256), qPrintable(QString::number(t.tcId)));
		}
		for (const Mlkem1024Vectors::Encaps &t : Mlkem1024Vectors::encaps) {
			QByteArray ek = QByteArray::fromHex(t.ek), m = QByteArray::fromHex(t.m);
			QByteArray c(MLKEM1024_CIPHERTEXTBYTES, 0), k(MLKEM1024_BYTES, 0);
			QCOMPARE(signet_mlkem1024_enc_derand((uint8_t *)c.data(), (uint8_t *)k.data(),
							     (const uint8_t *)ek.constData(), (const uint8_t *)m.constData()), 0);
			QVERIFY2(sha(c) == QByteArray(t.cSha256), qPrintable(QString::number(t.tcId)));
			QCOMPARE(k.toHex(), QByteArray(t.k));
		}
		for (const Mlkem1024Vectors::Decaps &t : Mlkem1024Vectors::decaps) {
			QByteArray dk = QByteArray::fromHex(t.dk), c = QByteArray::fromHex(t.c);
			QByteArray k(MLKEM1024_BYTES, 0);
			QCOMPARE(signet_mlkem1024_dec((uint8_t *)k.data(), (const uint8_t *)c.constData(),
						      (const uint8_t *)dk.constData()), 0);
			QCOMPARE(k.toHex(), QByteArray(t.k));
		}
	}

	// Backups sealed by 1.0 Beta 5 (format 1, X25519 alone) still open,
	// and the format 2 file below, made by this version, always will.
	void sealOpensEveryFormat()
	{
		QByteArray key = QByteArray::fromHex("000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f");
		QByteArray format1 = QByteArray::fromHex(
			"53474e545345414c010200002b03ab380c0fc66200000000000000000000000000000000000000000000000000000000"
			"000000005e1f3a6a2d64eba92b6b0a6c594260c08930fd80b43cc0ce4390b9cba5b689665eeb4c8318935ed5f95b12f3"
			"92f9d794bcc0a8153e6853c59b0ff18a8c6a5f4f915f8211f37276edb9f1f1a82bf7bb1206a9b6115b238da20b413ba5"
			"2deff484d6973e1555631e1bd8d25caa529ec247ce");
		QByteArray format2 = QByteArray::fromHex(
			"53474e545345414c02020000bec2c0ab508e35c300000000000000000000000000000000000000000000000000000000"
			"000000005760a912b47887424f011d0afbaa606d22149d8e8f622f8d11c2cb5b1fdcbc0f481dbdee63fb12b1e241a687"
			"a561cf01fd43a466e79702ec8490ccc8513a22decb00e2e78a64bfd446169b9acf9f40e0f5645dca1e7bf34304e532b7"
			"eb07c20bdbbcf342d8147da1a7c3644c524bce4d4a0070acf7d08589311cdd4f64acf5f624437e01fdb88dd5cc0acbe5"
			"b30de7e82c414262d4bb7301119bb8ad4f0ce86fcf28b34d08cf4935ee26ca935e1b2d97805f69ee7dc75a3969f5ed37"
			"437140e326fa831ceef9401260d8f51a361a22cdb1d767aee3b6e1aa07a41372ebe31fa1ad4fd0101afcb9a471afcc2b"
			"6631893abb6a725e24152e47e1782e22dca3541ac2bc0b4827554b180fa893cd3fc417ee72b86a30663b1df1dc21bcd8"
			"9a3367f3216318bae002cae08921401416039ab17935c5f8a6ae95e0eb49d26311d30a2880cbcafc00bd5d517774fc1c"
			"6e6e3f63e7eeb11419fc83a28a262562d5e0288b56bd8f1623d62b08690c528f38dacb8e411d619233fda64551d8efff"
			"ee22c174aea88c5f52def9d2d64fd2053791010d34c487b7b7464835a3f51f50260b9a7c3815cea0811b13f08f626cb9"
			"2c6635213940fcae18477b284bfc5c30c913e43d1705968ca5f27979213b890d2f306a7c5d79230e1ec3a53d4f624f38"
			"82bc6bbe5ca0e02f57e0aec0e352e53a3584ff20868ac0a7c422027fa4761ef86e528d760c7d9e1a4687d05a49f2e207"
			"dded4062302ce2ccdf2dae1a3eff2f932965491f7d370d479cf806a68f0bcc24c767ce0143ddae8660e088ae76cc8d1d"
			"4628755383c0eb748eb3830092d4ed721d1429fde3f6325c0d37ab49d30a9927344bbe551211dffc51d03919b7f4015c"
			"4fffc78dc733bda10deac6fe40fe011d2113513093cac6d31e46179ac52299b1c513e2e8b228f7a57efc547d5de8e36b"
			"ed9ca2ec9486e0aeee61460771b21401f22fdda2733e574f93ee3ece1f169b9a978d53347003a6363b7967e9dfa36285"
			"78a263136a3ddc36f526fc85cd5c8f1d5491f4f398512e5232add32df45ff573cd469f86183249013a3518b96641f8c1"
			"f82cba90f841fe252ee858a9d840140b7374dd704519df95f5d021f545acf48e837ac36f7c4d1a267ecc813070a4f1df"
			"22b3b916e8b8904143bf6ba205e1b025296e687ca63cab753dbc45378ddecf1cc4424512013c7cd3ed7319fdfee0a5fd"
			"5539961581121532d34624d3a342ad38c29af305b096368b27dfd33e111619d041460dbed5caf6815823bf81dd9fd6d1"
			"53467fa6a6e67536d1901e8a0b62dbf1677f7a9eed4443401860c22620097f6077b58f28a03a05fbfaa23004b13a6b00"
			"87881d2a1109bf42cbbe82e158d6234bf86ffb42c7fc0fcb96ae56b136952ff88fc0d75af9c77b931e7e4c65abc11c1f"
			"4f1a531181fd06118d7096ca9983e4472f89e3065d13fc2c09bbd204fe8aa1ed7ab5f30f5bf6ef38fb0b880e6d974653"
			"59afa33d3556a5ade4cacc5cf031b15cd9b3eaafbe438cbd42489314488eb3896080887cb2e1f56413c1718d77d341e1"
			"1d24f581de6184e62ccb32545af2c30161cc74141391c2c90db35b76a676f524b657f859885961aa901bbaaf0ca73690"
			"a0895b782bfd84c68ceffeacb339e4b8990ad7f34049a6ab85f0ba68524f1b1659a0e5edab63500716c789fd1c3bef48"
			"bf261e33603abbd34086ccd0d37458e3822ed0c4689c42e66aa02d52581b3450e88ae65c912c994143f5261aff012dc5"
			"3e41fe71fab48f4f09c32691a2415b6ef2e58d74e923189fd0b66c7a4e3445297606df6bb862fb6fbff8e52a7814f1d7"
			"daa21ff561d7888db025443655e139b962b74750f607e65b8169e7fc60e5f4a254b3c0adfca97b1fd0ace9029e7f4706"
			"721e1751192dc8bc4b0af81b38d49c55da951a720491662a94070e48dddee6245834e2d90f7e4bd400d48a31d6eab2ef"
			"f090d220b650abe2618114fc56e6e7d4b2128103abf4febaacc4e154849ce3f15584a77b247edf9b1a3bfcbe26a47ee1"
			"5ff31ad71fc9e6ae2575b3553dbad4da806f9000fd82cc79276d548e8a2cc17dcce4b0682aa9460f9ec909f221d5fc6a"
			"ea2b6c80531aacbd4e6e8f6b0f7df4c308b4c40b1c400d59d46645229295a127e4b98e4c9b37a655053d660fbe24ecfb"
			"db07cb46eef631315ca5b1641266de417ac0648d451df57a22ae673d5ccaef888c758f6dcf744e3828bbad83fa90fe65"
			"1f295cc87bd0843d4ecd9467e3a250697160f8eb42dc5a8bb47d945c53441f6627ced6231ddaace16af0530733d8a7c0"
			"190ef7cb4b15fb4b6c6cf1f13371f5af3bcf0dd41de07fd866fff4aae14575ce772d194eb506eb596e6e922629d44fb1"
			"bc317a0131");
		QByteArray back;
		BackupSeal::Header h;
		QVERIFY(BackupSeal::readHeader(format1, &h));
		QCOMPARE(h.version, 1);
		QCOMPARE(h.size, (int)BackupSeal::OLD_HEADER_SIZE);
		QVERIFY(BackupSeal::fits(key, h));
		QVERIFY(BackupSeal::open(format1, key, &back));
		QCOMPARE(back, QByteArray("Signet test backup, sealed in format 1 by 1.0 Beta 5."));

		QVERIFY(BackupSeal::readHeader(format2, &h));
		QCOMPARE(h.version, 2);
		QCOMPARE(h.size, (int)BackupSeal::HEADER_SIZE);
		QCOMPARE(h.pqCipher.size(), (int)BackupSeal::PQ_CIPHER_SIZE);
		QCOMPARE(h.fingerprint, BackupSeal::fingerprint(BackupSeal::padlockFor(key)));
		QVERIFY(BackupSeal::fits(key, h));
		QVERIFY(BackupSeal::open(format2, key, &back));
		QCOMPARE(back, QByteArray("Signet test backup, sealed in format 2 by 1.0 Beta 7."));
		QVERIFY(!BackupSeal::fits(BackupSeal::newCodeKey(), h));

		// A padlock set up before ML-KEM still seals, in format 1, until
		// sealing is set up again.
		BackupSeal::Padlock old;
		old.mode = BackupSeal::MODE_CODE;
		old.publicKey = BackupSeal::padlockFor(key).left(BackupSeal::OLD_PADLOCK_SIZE);
		QVERIFY(BackupSeal::usable(old.publicKey));
		QVERIFY(!BackupSeal::postQuantum(old.publicKey));
		QByteArray sealed = BackupSeal::seal(QByteArray("old padlock"), old);
		QCOMPARE(sealed.size(), 11 + BackupSeal::OLD_HEADER_SIZE + BackupSeal::TAG_SIZE);
		QVERIFY(BackupSeal::readHeader(sealed, &h));
		QCOMPARE(h.version, 1);
		QVERIFY(BackupSeal::open(sealed, key, &back));
		QCOMPARE(back, QByteArray("old padlock"));

		// An unknown format is refused rather than guessed at.
		QByteArray future = format2;
		future[8] = 3;
		QVERIFY(!BackupSeal::readHeader(future, &h));
		QVERIFY(!BackupSeal::open(future, key, &back));
	}

	// The same opening key always gives the same padlock, with both locks.
	void sealPadlockHasBothLocks()
	{
		QByteArray key = BackupSeal::newCodeKey();
		QByteArray padlock = BackupSeal::padlockFor(key);
		QCOMPARE(padlock.size(), (int)BackupSeal::PADLOCK_SIZE);
		QCOMPARE(BackupSeal::padlockFor(key), padlock);
		QVERIFY(BackupSeal::usable(padlock));
		QVERIFY(BackupSeal::postQuantum(padlock));
		QVERIFY(BackupSeal::padlockFor(BackupSeal::newCodeKey()).mid(32) != padlock.mid(32));
		// Damaged in config.json: wrong size, or an ML-KEM key that isn't one.
		QVERIFY(!BackupSeal::usable(padlock.left(padlock.size() - 1)));
		QVERIFY(!BackupSeal::usable(QByteArray()));
		QByteArray bad = padlock;
		bad.replace(32, 4, QByteArray(4, '\xff'));
		QVERIFY(!BackupSeal::usable(bad));
		BackupSeal::Padlock p;
		p.mode = BackupSeal::MODE_CODE;
		p.publicKey = bad;
		QVERIFY(BackupSeal::seal(QByteArray("x"), p).isEmpty());
	}

	void sealWithCodeRoundTrip()
	{
		QByteArray key = BackupSeal::newCodeKey();
		BackupSeal::Padlock p;
		p.mode = BackupSeal::MODE_CODE;
		p.publicKey = BackupSeal::padlockFor(key);
		QByteArray plain = randomBytes(5000);
		QByteArray sealed = BackupSeal::seal(plain, p);
		QCOMPARE(sealed.size(), plain.size() + BackupSeal::HEADER_SIZE + BackupSeal::TAG_SIZE);
		QVERIFY(BackupSeal::isSealed(sealed));
		QVERIFY(!BackupSeal::isSealed(plain));
		QVERIFY(!sealed.contains(plain.left(64)));

		BackupSeal::Header h;
		QVERIFY(BackupSeal::readHeader(sealed, &h));
		QCOMPARE(h.version, 2);
		QCOMPARE((int)h.mode, (int)BackupSeal::MODE_CODE);
		QCOMPARE(h.fingerprint, BackupSeal::fingerprint(p.publicKey));

		QByteArray back;
		QVERIFY(BackupSeal::open(sealed, key, &back));
		QCOMPARE(back, plain);

		// Each backup has its own one-time key.
		QByteArray again = BackupSeal::seal(plain, p);
		QVERIFY(again.mid(52, 32) != sealed.mid(52, 32));
		QVERIFY(again.mid(96, BackupSeal::PQ_CIPHER_SIZE) != sealed.mid(96, BackupSeal::PQ_CIPHER_SIZE));
		QVERIFY(BackupSeal::open(again, key, &back));
	}

	void sealRefusesTheWrongKeyAndAnyChange()
	{
		QByteArray key = BackupSeal::newCodeKey();
		BackupSeal::Padlock p;
		p.mode = BackupSeal::MODE_CODE;
		p.publicKey = BackupSeal::padlockFor(key);
		QByteArray sealed = BackupSeal::seal(randomBytes(2048), p);
		QByteArray back;
		QVERIFY(!BackupSeal::open(sealed, BackupSeal::newCodeKey(), &back));
		QVERIFY(back.isEmpty());
		// One byte changed anywhere: in the header, in the middle, in the tag.
		// The ML-KEM ciphertext is at 96 to 1663.
		for (int at : QList<int>{8, 9, 12, 60, 90, 96, 1000, (int)BackupSeal::HEADER_SIZE - 1,
					 (int)BackupSeal::HEADER_SIZE, (int)sealed.size() / 2, (int)sealed.size() - 1}) {
			QByteArray bad = sealed;
			bad[at] = char(bad[at] ^ 1);
			QVERIFY2(!BackupSeal::open(bad, key, &back), qPrintable(QString::number(at)));
			QVERIFY(back.isEmpty());
		}
		QVERIFY(!BackupSeal::open(sealed.left(sealed.size() - 1), key, &back));
		QVERIFY(!BackupSeal::open(sealed.left(BackupSeal::HEADER_SIZE + BackupSeal::TAG_SIZE - 1), key, &back));
		// A padlock that isn't a real key is refused.
		BackupSeal::Padlock broken = p;
		broken.publicKey = QByteArray(32, 0);
		QVERIFY(BackupSeal::seal(randomBytes(64), broken).isEmpty());
		broken.publicKey = QByteArray(32, 0) + p.publicKey.mid(32);
		QVERIFY(BackupSeal::seal(randomBytes(64), broken).isEmpty());
	}

	void sealBackupCodeText()
	{
		QByteArray key = BackupSeal::newCodeKey();
		QString text = BackupSeal::codeText(key);
		QCOMPARE(text.size(), 55 + 10);
		QCOMPARE(text.count('-'), 10);
		QByteArray back;
		QVERIFY(BackupSeal::parseCode(text, &back));
		QCOMPARE(back, key);
		// Typed by hand: lower case, spaces, O for 0, l for 1.
		QString typed = text.toLower().replace('-', ' ').replace('0', 'o').replace('1', 'l');
		QVERIFY(BackupSeal::parseCode(typed, &back));
		QCOMPARE(back, key);
		// One letter wrong, or one missing.
		QString wrong = text;
		wrong[3] = wrong[3] == QLatin1Char('A') ? QLatin1Char('B') : QLatin1Char('A');
		QVERIFY(!BackupSeal::parseCode(wrong, &back));
		QVERIFY(!BackupSeal::parseCode(text.left(text.size() - 1), &back));
		QVERIFY(!BackupSeal::parseCode(QString(), &back));
	}

	void sealWithYubiKey()
	{
		QByteArray sealSalt = BackupSeal::newSealSalt();
		QByteArray challenge = BackupSeal::challenge(sealSalt);
		QCOMPARE(challenge.size(), (int)CHALLENGE_SIZE);
		// Never the challenge an unlock would use.
		QVERIFY(challenge != challengeForSalt(sealSalt));
		QCOMPARE(BackupSeal::challenge(sealSalt), challenge);

		// The YubiKey's answer, and the same from the recovery secret.
		QByteArray answer = softwareResponse(m_secret, challenge, PAD_VARIABLE);
		QByteArray key = BackupSeal::keyFromResponse(answer, sealSalt);
		QCOMPARE(key.size(), 32);
		BackupSeal::Padlock p;
		p.mode = BackupSeal::MODE_YUBIKEY;
		p.publicKey = BackupSeal::padlockFor(key);
		p.sealSalt = sealSalt;
		p.slot = 2;
		p.padMode = PAD_VARIABLE;
		QByteArray plain = randomBytes(4096);
		QByteArray sealed = BackupSeal::seal(plain, p);
		BackupSeal::Header h;
		QVERIFY(BackupSeal::readHeader(sealed, &h));
		QCOMPARE((int)h.mode, (int)BackupSeal::MODE_YUBIKEY);
		QCOMPARE(h.slot, 2);
		QCOMPARE(h.padMode, (int)PAD_VARIABLE);
		QCOMPARE(h.sealSalt, sealSalt);

		QByteArray again = BackupSeal::keyFromResponse(
			softwareResponse(m_secret, BackupSeal::challenge(h.sealSalt), h.padMode), h.sealSalt);
		QByteArray back;
		QVERIFY(BackupSeal::open(sealed, again, &back));
		QCOMPARE(back, plain);
		// Another YubiKey's answer doesn't open it.
		QByteArray other = BackupSeal::keyFromResponse(
			softwareResponse(randomBytes(20), challenge, PAD_VARIABLE), sealSalt);
		QVERIFY(!BackupSeal::open(sealed, other, &back));
	}
};

QTEST_GUILESS_MAIN(HwKeyTest)
#include "tst_hwkey.moc"

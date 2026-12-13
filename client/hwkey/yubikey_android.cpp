// The Android YubiKey driver.
//
// A phone has one USB port, and the Signet is plugged into it. So the
// YubiKey is reached over NFC: the user holds a YubiKey 5 NFC (or NEO)
// against the phone. If a YubiKey is plugged in over USB instead (through
// a hub, next to the Signet), that is used first, with exactly the same
// keyboard-interface code as the desktop app.
//
// Either way the YubiKey gets the same 64-byte challenge to the same slot
// as on the desktop (see loginkey.cpp), so its 20-byte answer, and the
// login key made from it, are the same bytes.
//
// The Java halves are YubiKeyNfc.java and YubiKeyUsb.java. Everything here
// runs on LoginKeyJob's worker thread, never on the screen's thread.

#include "yubikey.h"
#include "yubikeyapdu.h"
#include "yubikeyhid.h"
#include "loginkey.h"

#include <QAndroidJniEnvironment>
#include <QAndroidJniObject>
#include <QElapsedTimer>
#include <QThread>

namespace HwKey {

namespace {

const char NFC_CLASS[] = "com/nthdimtech/YubiKeyNfc";
const char USB_CLASS[] = "com/nthdimtech/YubiKeyUsb";

// How long to wait for the user to hold the key to the phone. (Over USB
// the key itself stops waiting for a touch after about 15 seconds.)
const int NFC_WAIT_MS = 30000;

// Java's answer codes (YubiKeyNfc.START_*, YubiKeyUsb.OPEN_*).
enum { NFC_START_OK = 0, NFC_START_NO_NFC = 1, NFC_START_OFF = 2 };
enum { USB_OPEN_OK = 0, USB_OPEN_NO_KEY = 1, USB_OPEN_DENIED = 2 };

bool canceled(const QAtomicInt *cancel)
{
	return cancel && cancel->loadAcquire() != 0;
}

void clearException(QAndroidJniEnvironment &env)
{
	if (env->ExceptionCheck()) {
		env->ExceptionDescribe();
		env->ExceptionClear();
	}
}

jbyteArray toJava(QAndroidJniEnvironment &env, const QByteArray &data)
{
	jbyteArray a = env->NewByteArray(data.size());
	if (a) {
		env->SetByteArrayRegion(a, 0, data.size(), (const jbyte *)data.constData());
	}
	return a;
}

// Overwrites a Java byte array before letting it go.
void wipeJava(QAndroidJniEnvironment &env, jbyteArray a)
{
	if (!a) {
		return;
	}
	jsize n = env->GetArrayLength(a);
	if (n > 0) {
		QByteArray zeros(n, 0);
		env->SetByteArrayRegion(a, 0, n, (const jbyte *)zeros.constData());
	}
	env->DeleteLocalRef(a);
}

// ---------------------------------------------------------------- NFC

class NfcCard : public ApduTransport
{
public:
	bool transmit(const QByteArray &apdu, QByteArray &reply) override
	{
		reply.clear();
		QAndroidJniEnvironment env;
		jbyteArray in = toJava(env, apdu);
		if (!in) {
			clearException(env);
			return false;
		}
		QAndroidJniObject out = QAndroidJniObject::callStaticObjectMethod(
			NFC_CLASS, "transceive", "([B)[B", in);
		clearException(env);
		wipeJava(env, in);
		if (!out.isValid()) {
			return false; // the key left the phone
		}
		jbyteArray arr = (jbyteArray)out.object();
		jsize n = env->GetArrayLength(arr);
		reply = QByteArray((int)n, 0);
		env->GetByteArrayRegion(arr, 0, n, (jbyte *)reply.data());
		if (n > 0) {
			QByteArray zeros((int)n, 0);
			env->SetByteArrayRegion(arr, 0, n, (const jbyte *)zeros.constData());
		}
		return true;
	}
};

// ---------------------------------------------------------------- USB

class AndroidOtpDevice : public OtpHidDevice
{
public:
	~AndroidOtpDevice() override
	{
		QAndroidJniObject::callStaticMethod<void>(USB_CLASS, "close", "()V");
		QAndroidJniEnvironment env;
		clearException(env);
	}
	bool getFeature(unsigned char report[8]) override
	{
		QAndroidJniEnvironment env;
		jbyteArray a = env->NewByteArray(8);
		if (!a) {
			clearException(env);
			return false;
		}
		jboolean ok = QAndroidJniObject::callStaticMethod<jboolean>(USB_CLASS, "getFeature", "([B)Z", a);
		clearException(env);
		if (ok) {
			env->GetByteArrayRegion(a, 0, 8, (jbyte *)report);
		}
		wipeJava(env, a);
		return ok;
	}
	bool setFeature(const unsigned char report[8]) override
	{
		QAndroidJniEnvironment env;
		jbyteArray a = env->NewByteArray(8);
		if (!a) {
			clearException(env);
			return false;
		}
		env->SetByteArrayRegion(a, 0, 8, (const jbyte *)report);
		jboolean ok = QAndroidJniObject::callStaticMethod<jboolean>(USB_CLASS, "setFeature", "([B)Z", a);
		clearException(env);
		wipeJava(env, a);
		return ok;
	}
};

} // namespace

// Used by HidYubiKey (yubikeyhid.cpp). Android lets an app open one USB
// YubiKey at a time; that is all we need.
Status openOtpHidDevices(QList<OtpHidDevice *> &devices)
{
	jint rv = QAndroidJniObject::callStaticMethod<jint>(USB_CLASS, "open", "()I");
	QAndroidJniEnvironment env;
	if (env->ExceptionCheck()) {
		clearException(env);
		return STATUS_NO_KEY;
	}
	if (rv == USB_OPEN_OK) {
		devices.append(new AndroidOtpDevice());
		return STATUS_OK;
	}
	return rv == USB_OPEN_DENIED ? STATUS_ACCESS_DENIED : STATUS_NO_KEY;
}

Status NfcYubiKey::challengeResponse(int slot, const QByteArray &challenge, QByteArray &response,
				     quint32 *serial, const QAtomicInt *cancel, bool *waitedForTouch)
{
	// Holding the key to the phone is the user's physical action, but
	// the key can't tell us whether its slot requires a touch (over NFC
	// it never asks for one). So, as with the desktop's smart-card
	// driver, the caller judges by how long the answer took.
	if (waitedForTouch) {
		*waitedForTouch = false;
	}
	wipe(response);
	if (serial) {
		*serial = 0;
	}
	if ((slot != 1 && slot != 2) || challenge.size() != CHALLENGE_SIZE) {
		return STATUS_ERROR;
	}

	jint started = QAndroidJniObject::callStaticMethod<jint>(NFC_CLASS, "start", "()I");
	{
		QAndroidJniEnvironment env;
		if (env->ExceptionCheck()) {
			clearException(env);
			return STATUS_NO_NFC;
		}
	}
	if (started == NFC_START_NO_NFC) {
		return STATUS_NO_NFC;
	}
	if (started == NFC_START_OFF) {
		return STATUS_NFC_OFF;
	}

	bool sawOtherCard = false;
	Status result = STATUS_TOUCH_TIMEOUT;
	QElapsedTimer timer;
	timer.start();
	while (timer.elapsed() < NFC_WAIT_MS) {
		if (canceled(cancel)) {
			result = STATUS_CANCELED;
			break;
		}
		jboolean here = QAndroidJniObject::callStaticMethod<jboolean>(NFC_CLASS, "waitForTag", "(I)Z", (jint)100);
		{
			QAndroidJniEnvironment env;
			clearException(env);
		}
		if (!here) {
			continue;
		}
		NfcCard card;
		Status s = otpApduChallenge(card, slot, challenge, response, serial);
		QAndroidJniObject::callStaticMethod<void>(NFC_CLASS, "releaseTag", "()V");
		{
			QAndroidJniEnvironment env;
			clearException(env);
		}
		if (s == STATUS_NO_KEY) {
			// A bank card, or a YubiKey with OTP switched off for NFC.
			// Keep waiting for the right key.
			sawOtherCard = true;
			continue;
		}
		if (s == STATUS_ERROR) {
			// Usually the key was taken away too soon. Wait for the
			// next tap.
			wipe(response);
			continue;
		}
		result = s;
		break;
	}
	QAndroidJniObject::callStaticMethod<void>(NFC_CLASS, "stop", "()V");
	{
		QAndroidJniEnvironment env;
		clearException(env);
	}
	if (result != STATUS_OK) {
		wipe(response);
		if (serial) {
			*serial = 0;
		}
	}
	if (result == STATUS_TOUCH_TIMEOUT && sawOtherCard) {
		result = STATUS_NOT_A_YUBIKEY;
	}
	return result;
}

Status YubiKeyDriver::challengeResponse(int slot, const QByteArray &challenge, QByteArray &response,
					quint32 *serial, const QAtomicInt *cancel, bool *waitedForTouch)
{
	// A YubiKey plugged in over USB (with a hub) first: it can show that
	// it waited for a touch, just like on the desktop.
	Status h = m_hid.challengeResponse(slot, challenge, response, serial, cancel, waitedForTouch);
	if (h != STATUS_NO_KEY && h != STATUS_ACCESS_DENIED) {
		return h;
	}
	// Otherwise NFC, which is the usual way on a phone.
	return m_nfc.challengeResponse(slot, challenge, response, serial, cancel, waitedForTouch);
}

} // namespace HwKey

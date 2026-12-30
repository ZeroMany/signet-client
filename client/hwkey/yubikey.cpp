#include "yubikey.h"
#include "loginkey.h"

#include <QAtomicPointer>
#include <QAtomicInt>
#include <QElapsedTimer>
#include <cstring>

// Android has no PC/SC; it reaches the key over NFC (yubikey_android.cpp).
#if defined(Q_OS_ANDROID)
// nothing
#elif defined(_WIN32)
#include <windows.h>
#include <winscard.h>
#define HWKEY_LIST_READERS SCardListReadersA
#define HWKEY_CONNECT SCardConnectA
typedef LPSTR hwkey_reader_list_t;
#elif defined(__APPLE__)
#include <PCSC/winscard.h>
#include <PCSC/wintypes.h>
#define HWKEY_LIST_READERS SCardListReaders
#define HWKEY_CONNECT SCardConnect
typedef char *hwkey_reader_list_t;
#else
#include <winscard.h>
#define HWKEY_LIST_READERS SCardListReaders
#define HWKEY_CONNECT SCardConnect
typedef char *hwkey_reader_list_t;
#endif

namespace HwKey {

namespace {

QAtomicPointer<ChallengeResponder> g_testResponder;
QAtomicInt g_minimumTouchMs(250);
QAtomicInt g_retryPauseMs(1200);

#ifndef Q_OS_ANDROID

// The YubiKey "OTP" application, which holds the two challenge-response
// slots. Selecting it by this ID also tells us the card is a YubiKey.
const unsigned char OTP_AID[] = {0xA0, 0x00, 0x00, 0x05, 0x27, 0x20, 0x01};
const unsigned char INS_SELECT = 0xA4;
const unsigned char INS_API_REQ = 0x01;
const unsigned char INS_GET_RESPONSE = 0xC0;
const unsigned char CMD_GET_SERIAL = 0x10;
const unsigned char CMD_HMAC_SLOT1 = 0x30;
const unsigned char CMD_HMAC_SLOT2 = 0x38;

struct Card {
	SCARDHANDLE handle = 0;
	DWORD protocol = 0;
};

const SCARD_IO_REQUEST *pciFor(DWORD protocol)
{
	return protocol == SCARD_PROTOCOL_T0 ? SCARD_PCI_T0 : SCARD_PCI_T1;
}

// Sends one command (APDU) and collects the full answer, including the
// 2-byte status word at the end. Returns false if the card didn't answer.
bool transmit(const Card &card, const QByteArray &apdu, QByteArray &reply)
{
	reply.clear();
	QByteArray cmd = apdu;
	for (int round = 0; round < 8; round++) {
		unsigned char buf[258];
		DWORD len = sizeof(buf);
		LONG rv = SCardTransmit(card.handle, pciFor(card.protocol),
					(const unsigned char *)cmd.constData(), (DWORD)cmd.size(),
					nullptr, buf, &len);
		if (rv != (LONG)SCARD_S_SUCCESS || len < 2) {
			wipe(cmd);
			return false;
		}
		unsigned char sw1 = buf[len - 2];
		unsigned char sw2 = buf[len - 1];
		reply.append((const char *)buf, (int)len - 2);
		memset(buf, 0, sizeof(buf));
		if (sw1 == 0x61) {
			// More answer waiting: ask for the rest.
			wipe(cmd);
			cmd = QByteArray(5, 0);
			cmd[1] = (char)INS_GET_RESPONSE;
			cmd[4] = (char)sw2;
			continue;
		}
		reply.append((char)sw1);
		reply.append((char)sw2);
		wipe(cmd);
		return true;
	}
	wipe(cmd);
	return false;
}

unsigned int statusWord(const QByteArray &reply)
{
	int n = reply.size();
	return ((unsigned int)(unsigned char)reply.at(n - 2) << 8) | (unsigned char)reply.at(n - 1);
}

bool selectOtp(const Card &card)
{
	QByteArray apdu;
	apdu.append((char)0x00);
	apdu.append((char)INS_SELECT);
	apdu.append((char)0x04);
	apdu.append((char)0x00);
	apdu.append((char)sizeof(OTP_AID));
	apdu.append((const char *)OTP_AID, sizeof(OTP_AID));
	QByteArray reply;
	return transmit(card, apdu, reply) && statusWord(reply) == 0x9000;
}

// Closes the connection and the PC/SC session when it goes out of scope.
struct Session {
	SCARDCONTEXT ctx = 0;
	bool haveCtx = false;
	Card card;
	bool haveCard = false;
	~Session()
	{
		if (haveCard) {
			SCardDisconnect(card.handle, SCARD_LEAVE_CARD);
		}
		if (haveCtx) {
			SCardReleaseContext(ctx);
		}
	}
};
#endif // !Q_OS_ANDROID

} // namespace

ChallengeResponder *responder()
{
	static YubiKeyDriver real;
	ChallengeResponder *t = g_testResponder.loadAcquire();
	return t ? t : &real;
}

void setResponderForTesting(ChallengeResponder *r)
{
	g_testResponder.storeRelease(r);
}

int minimumTouchMs()
{
	return g_minimumTouchMs.loadAcquire();
}

void setMinimumTouchMsForTesting(int ms)
{
	g_minimumTouchMs.storeRelease(ms);
}

int retryPauseMs()
{
	return g_retryPauseMs.loadAcquire();
}

void setRetryPauseMsForTesting(int ms)
{
	g_retryPauseMs.storeRelease(ms);
}

#ifndef Q_OS_ANDROID
namespace {

// The key's serial number, or 0 if it doesn't show it.
quint32 readSerial(const Card &card)
{
	QByteArray apdu(5, 0);
	apdu[1] = (char)INS_API_REQ;
	apdu[2] = (char)CMD_GET_SERIAL;
	apdu[4] = 4;
	QByteArray reply;
	if (!transmit(card, apdu, reply) || statusWord(reply) != 0x9000 || reply.size() < 6) {
		return 0;
	}
	const unsigned char *b = (const unsigned char *)reply.constData();
	return ((quint32)b[0] << 24) | ((quint32)b[1] << 16) | ((quint32)b[2] << 8) | b[3];
}

} // namespace

Status YubiKeyDriver::challengeResponse(int slot, const QByteArray &challenge, QByteArray &response,
					quint32 *serial, const QAtomicInt *cancel, bool *waitedForTouch)
{
	Status h = m_hid.challengeResponse(slot, challenge, response, serial, cancel, waitedForTouch);
	if (h != STATUS_NO_KEY && h != STATUS_ACCESS_DENIED) {
		return h;
	}
	// The keyboard interface isn't there or can't be opened (for example
	// it was switched off in YubiKey Manager). Try the smart-card one.
	Status p = m_pcsc.challengeResponse(slot, challenge, response, serial, cancel, waitedForTouch);
	if (p == STATUS_NO_KEY || p == STATUS_NO_SMARTCARD_SERVICE) {
		// Neither found a key. If the keyboard interface was refused,
		// that is the more useful thing to tell the user.
		return h == STATUS_ACCESS_DENIED ? h : p;
	}
	if (p == STATUS_TOUCH_UNAVAILABLE && h == STATUS_ACCESS_DENIED) {
		return h;
	}
	return p;
}

Status PcscYubiKey::challengeResponse(int slot, const QByteArray &challenge, QByteArray &response,
				      quint32 *serial, const QAtomicInt *cancel, bool *waitedForTouch)
{
	Q_UNUSED(cancel); // a smart-card command can't be interrupted
	if (waitedForTouch) {
		*waitedForTouch = false; // this interface never waits for a touch
	}
	wipe(response);
	if (serial) {
		*serial = 0;
	}
	if ((slot != 1 && slot != 2) || challenge.size() != CHALLENGE_SIZE) {
		return STATUS_ERROR;
	}

	Session s;
	LONG rv = SCardEstablishContext(SCARD_SCOPE_USER, nullptr, nullptr, &s.ctx);
	if (rv != (LONG)SCARD_S_SUCCESS) {
		return STATUS_NO_SMARTCARD_SERVICE;
	}
	s.haveCtx = true;

	DWORD listLen = 0;
	rv = HWKEY_LIST_READERS(s.ctx, nullptr, nullptr, &listLen);
	if (rv == (LONG)SCARD_E_NO_READERS_AVAILABLE || (rv == (LONG)SCARD_S_SUCCESS && listLen <= 1)) {
		return STATUS_NO_KEY;
	}
	if (rv == (LONG)SCARD_E_NO_SERVICE
#ifdef SCARD_E_SERVICE_STOPPED
	    || rv == (LONG)SCARD_E_SERVICE_STOPPED
#endif
	   ) {
		return STATUS_NO_SMARTCARD_SERVICE;
	}
	if (rv != (LONG)SCARD_S_SUCCESS) {
		return STATUS_ERROR;
	}
	QByteArray names((int)listLen, 0);
	rv = HWKEY_LIST_READERS(s.ctx, nullptr, (hwkey_reader_list_t)names.data(), &listLen);
	if (rv == (LONG)SCARD_E_NO_READERS_AVAILABLE) {
		return STATUS_NO_KEY;
	}
	if (rv != (LONG)SCARD_S_SUCCESS) {
		return STATUS_ERROR;
	}

	// The list is "name\0name\0\0". Find every reader holding a YubiKey.
	int found = 0;
	const char *p = names.constData();
	const char *end = p + names.size();
	while (p < end && *p) {
		Card c;
		rv = HWKEY_CONNECT(s.ctx, p, SCARD_SHARE_SHARED,
				   SCARD_PROTOCOL_T0 | SCARD_PROTOCOL_T1, &c.handle, &c.protocol);
		if (rv == (LONG)SCARD_S_SUCCESS) {
			if (selectOtp(c)) {
				found++;
				if (!s.haveCard) {
					s.card = c;
					s.haveCard = true;
					c.handle = 0;
				}
			}
			if (c.handle) {
				SCardDisconnect(c.handle, SCARD_LEAVE_CARD);
			}
		}
		p += strlen(p) + 1;
	}
	if (found == 0) {
		return STATUS_NO_KEY;
	}
	if (found > 1) {
		// Don't guess which one the user meant.
		return STATUS_MULTIPLE_KEYS;
	}

	if (serial) {
		*serial = readSerial(s.card);
	}
	// Select again right before asking, in case something else used the
	// key in between.
	if (!selectOtp(s.card)) {
		return STATUS_ERROR;
	}
	QByteArray apdu;
	apdu.append((char)0x00);
	apdu.append((char)INS_API_REQ);
	apdu.append((char)(slot == 1 ? CMD_HMAC_SLOT1 : CMD_HMAC_SLOT2));
	apdu.append((char)0x00);
	apdu.append((char)CHALLENGE_SIZE);
	apdu.append(challenge);

	QElapsedTimer timer;
	timer.start();
	QByteArray reply;
	bool ok = transmit(s.card, apdu, reply);
	wipe(apdu);
	if (!ok) {
		wipe(reply);
		return STATUS_ERROR;
	}
	unsigned int sw = statusWord(reply);
	Status result;
	if (sw == 0x9000 && reply.size() == RESPONSE_SIZE + 2) {
		response = reply.left(RESPONSE_SIZE);
		result = STATUS_OK;
	} else if (sw == 0x9000) {
		// Answered, but without data: the slot is empty or holds
		// something other than challenge-response.
		result = STATUS_SLOT_NOT_CONFIGURED;
	} else if (sw == 0x6985) {
		// "Conditions not satisfied". Straight away, it means the slot
		// wants a touch and this connection can't wait for one.
		result = timer.elapsed() < 3000 ? STATUS_TOUCH_UNAVAILABLE : STATUS_TOUCH_TIMEOUT;
	} else if ((sw & 0xff00) == 0x6a00 || (sw & 0xff00) == 0x6d00) {
		result = STATUS_SLOT_NOT_CONFIGURED;
	} else {
		result = STATUS_ERROR;
	}
	wipe(reply);
	return result;
}
#endif // !Q_OS_ANDROID

QString statusMessage(Status status, int slot)
{
	QString slotText = slot ? QString("slot %1").arg(slot) : QString("the chosen slot");
	switch (status) {
	case STATUS_OK:
		return QString();
	case STATUS_CANCELED:
		return "Canceled. Nothing was sent to your Signet.";
	case STATUS_NO_SMARTCARD_SERVICE:
#if defined(__linux__)
		return "The smart-card service (pcscd) isn't running, or isn't letting this app use it, so the "
		       "app can't talk to your YubiKey. Install and start it, for example: sudo apt install pcscd, "
		       "then sudo systemctl enable --now pcscd.socket";
#else
		return "The computer's smart-card service isn't available, so the app can't talk to your YubiKey.";
#endif
	case STATUS_MULTIPLE_KEYS:
		return "More than one YubiKey is plugged in. Leave only the one you want to use, and try again.";
	case STATUS_SLOT_NOT_CONFIGURED:
		return QString("Your YubiKey's %1 isn't set up for challenge-response. Set it up in YubiKey "
			       "Manager (Applications, OTP, Challenge-response) with 'Require touch' ticked.").arg(slotText);
#ifdef Q_OS_ANDROID
	case STATUS_NO_KEY:
	case STATUS_TOUCH_TIMEOUT:
		return "No YubiKey was held to the phone in time. Try again: hold the YubiKey flat against the "
		       "back of the phone, near the NFC reader (often near the camera), until the message closes.";
	case STATUS_NO_NFC:
		return "This phone has no NFC, so it can't reach a YubiKey without a cable. Connect the Signet "
		       "and the YubiKey through a USB hub, or unlock with your recovery secret.";
	case STATUS_NFC_OFF:
		return "NFC is switched off on this phone. Switch it on in the phone's Settings (search for NFC), "
		       "then try again.";
	case STATUS_NOT_A_YUBIKEY:
		return "Something was held to the phone, but it didn't answer like a YubiKey. Use a YubiKey 5 NFC "
		       "(or NEO). If it is one, check in YubiKey Manager that OTP is switched on for NFC "
		       "(Interfaces, NFC).";
	case STATUS_SAME_KEY:
		return "That is the same YubiKey. Take it away and use your backup YubiKey instead.";
	case STATUS_ACCESS_DENIED:
		return "Android didn't let the app use the USB YubiKey. Unplug it, plug it back in, and allow "
		       "Signet Vibe to use it when asked. Or unplug it and hold it to the phone (NFC) instead.";
#else
	case STATUS_NO_KEY:
		return "No YubiKey found. Plug it in and try again. (Its smart-card interface, CCID, must be "
		       "switched on. It is by default.)";
	case STATUS_TOUCH_TIMEOUT:
		return "The YubiKey wasn't touched in time. Try again and touch the key while it blinks.";
#endif
	case STATUS_TOUCH_NOT_REQUIRED:
#ifdef Q_OS_ANDROID
		return QString("Your YubiKey's %1 answered twice straight away. If the key was lying on the "
			       "phone, take it away, try again, and hold it to the phone only when asked. "
			       "If it was plugged in over USB, turn on 'Require touch' for this slot in "
			       "YubiKey Manager, keeping the same secret.").arg(slotText);
#endif
		return QString("Your YubiKey's %1 answered twice without waiting for a touch. For safety the "
			       "app only accepts a slot that requires a touch. If your finger was resting on "
			       "the key, try again and touch it only when it blinks. Otherwise turn on "
			       "'Require touch' for this slot in YubiKey Manager, keeping the same secret.").arg(slotText);
	case STATUS_BAD_SETTINGS:
		return "Your Signet reported login settings this app doesn't recognise or that look damaged, "
		       "so nothing was sent to it. If this is your own Signet, it may be faulty or tampered with.";
	case STATUS_WEAK_SETTINGS:
		return "Your Signet asks for weaker password protection than this app allows (an unlock time "
		       "below 4), so nothing was sent to it. A fake or tampered Signet could do this to get a "
		       "form of your password that is easy to crack. If this is your own Signet, raise its "
		       "unlock time to 6 with an earlier version of the app (Device, Change master password), "
		       "then use this version again.";
	case STATUS_BAD_SECRET:
		return "That recovery secret isn't valid. It should be the slot's secret in hexadecimal "
		       "(0-9 and a-f), up to 40 characters.";
	case STATUS_PROOF_MISMATCH:
		return "That doesn't give the same answer as your YubiKey, so it couldn't be used to recover "
		       "your vault. Check the secret (or that the backup key's slot holds the same secret) and try again.";
#ifndef Q_OS_ANDROID
	case STATUS_SAME_KEY:
		return "That is the same YubiKey. Unplug it and plug in your backup YubiKey instead.";
	case STATUS_ACCESS_DENIED:
#if defined(__APPLE__)
		return "macOS didn't let the app open your YubiKey. Open System Settings, Privacy & Security, "
		       "Input Monitoring, switch Signet Vibe on, then restart the app and try again.";
#elif defined(__linux__)
		return "Linux didn't let the app open your YubiKey's keyboard interface. Install Yubico's "
		       "device rules (for example: sudo apt install yubikey-personalization, or the "
		       "70-yubikey.rules file described in YUBIKEY.md), unplug the key, plug it back in, and try again.";
#else
		return "The computer didn't let the app open your YubiKey. Unplug it, plug it back in, and try again.";
#endif
#endif // !Q_OS_ANDROID
	case STATUS_TOUCH_UNAVAILABLE:
		return "Your YubiKey refused at once, because its slot needs a touch and the app could only reach "
		       "the key's smart-card interface, which can't wait for one. In YubiKey Manager, under "
		       "Interfaces, make sure OTP is switched on for USB, then unplug and replug the key.";
	case STATUS_ERROR:
	default:
#ifdef Q_OS_ANDROID
		return "Something went wrong talking to the YubiKey. Hold it still against the phone until the "
		       "message closes (or unplug and replug a USB YubiKey), and try again.";
#endif
		return "Something went wrong talking to the YubiKey. Unplug it, plug it back in, and try again.";
	}
}

} // namespace HwKey

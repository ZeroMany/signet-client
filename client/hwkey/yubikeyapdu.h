#ifndef HWKEY_YUBIKEYAPDU_H
#define HWKEY_YUBIKEYAPDU_H

// Asking a YubiKey's challenge-response slot through smart-card commands
// (APDUs). The Android app uses this over NFC (yubikey_android.cpp). The
// commands are the same ones the desktop app's smart-card driver sends
// (PcscYubiKey in yubikey.cpp): select the OTP application, read the
// serial number, then send the 64-byte challenge to slot 1 or 2.
//
// Only bytes go in and out here, so the tests can use a pretend card.

#include <QByteArray>

#include "yubikey.h"

namespace HwKey {

class ApduTransport
{
public:
	virtual ~ApduTransport() {}
	// Sends one command and returns the card's answer, including the
	// 2-byte status word at the end. False if the card didn't answer (for
	// example, it was taken away from the phone).
	virtual bool transmit(const QByteArray &apdu, QByteArray &reply) = 0;
};

// Returns STATUS_OK with the 20-byte `response` (and `serial`, 0 if the
// key doesn't show it), STATUS_NO_KEY if the card isn't a YubiKey with
// the OTP application, STATUS_SLOT_NOT_CONFIGURED, or STATUS_ERROR if the
// card stopped answering part way.
Status otpApduChallenge(ApduTransport &card, int slot, const QByteArray &challenge,
			QByteArray &response, quint32 *serial);

} // namespace HwKey

#endif

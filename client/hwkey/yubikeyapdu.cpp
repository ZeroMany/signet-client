#include "yubikeyapdu.h"
#include "loginkey.h"

namespace HwKey {

namespace {

// Same values as the desktop smart-card driver (yubikey.cpp).
const unsigned char OTP_AID[] = {0xA0, 0x00, 0x00, 0x05, 0x27, 0x20, 0x01};
const unsigned char INS_SELECT = 0xA4;
const unsigned char INS_API_REQ = 0x01;
const unsigned char INS_GET_RESPONSE = 0xC0;
const unsigned char CMD_GET_SERIAL = 0x10;
const unsigned char CMD_HMAC_SLOT1 = 0x30;
const unsigned char CMD_HMAC_SLOT2 = 0x38;

// Sends a command and collects the whole answer (asking for more while
// the card says "61 xx"), ending with the status word.
bool exchange(ApduTransport &card, const QByteArray &apdu, QByteArray &reply)
{
	reply.clear();
	QByteArray cmd = apdu;
	for (int round = 0; round < 8; round++) {
		QByteArray part;
		if (!card.transmit(cmd, part) || part.size() < 2) {
			wipe(cmd);
			wipe(part);
			wipe(reply);
			return false;
		}
		unsigned char sw1 = (unsigned char)part.at(part.size() - 2);
		unsigned char sw2 = (unsigned char)part.at(part.size() - 1);
		reply.append(part.constData(), part.size() - 2);
		wipe(part);
		wipe(cmd);
		if (sw1 == 0x61) {
			cmd = QByteArray(5, 0);
			cmd[1] = (char)INS_GET_RESPONSE;
			cmd[4] = (char)sw2;
			continue;
		}
		reply.append((char)sw1);
		reply.append((char)sw2);
		return true;
	}
	wipe(cmd);
	wipe(reply);
	return false;
}

unsigned int statusWord(const QByteArray &reply)
{
	int n = reply.size();
	return ((unsigned int)(unsigned char)reply.at(n - 2) << 8) | (unsigned char)reply.at(n - 1);
}

// 1 = selected, 0 = not a YubiKey OTP application, -1 = card gone.
int selectOtp(ApduTransport &card)
{
	QByteArray apdu;
	apdu.append((char)0x00);
	apdu.append((char)INS_SELECT);
	apdu.append((char)0x04);
	apdu.append((char)0x00);
	apdu.append((char)sizeof(OTP_AID));
	apdu.append((const char *)OTP_AID, sizeof(OTP_AID));
	QByteArray reply;
	if (!exchange(card, apdu, reply)) {
		return -1;
	}
	return statusWord(reply) == 0x9000 ? 1 : 0;
}

} // namespace

Status otpApduChallenge(ApduTransport &card, int slot, const QByteArray &challenge,
			QByteArray &response, quint32 *serial)
{
	wipe(response);
	if (serial) {
		*serial = 0;
	}
	if ((slot != 1 && slot != 2) || challenge.size() != CHALLENGE_SIZE) {
		return STATUS_ERROR;
	}
	int sel = selectOtp(card);
	if (sel < 0) {
		return STATUS_ERROR;
	}
	if (sel == 0) {
		return STATUS_NO_KEY;
	}

	if (serial) {
		QByteArray apdu(5, 0);
		apdu[1] = (char)INS_API_REQ;
		apdu[2] = (char)CMD_GET_SERIAL;
		apdu[4] = 4;
		QByteArray reply;
		if (!exchange(card, apdu, reply)) {
			return STATUS_ERROR;
		}
		if (statusWord(reply) == 0x9000 && reply.size() >= 6) {
			const unsigned char *b = (const unsigned char *)reply.constData();
			*serial = ((quint32)b[0] << 24) | ((quint32)b[1] << 16) | ((quint32)b[2] << 8) | b[3];
		}
	}

	QByteArray apdu;
	apdu.append((char)0x00);
	apdu.append((char)INS_API_REQ);
	apdu.append((char)(slot == 1 ? CMD_HMAC_SLOT1 : CMD_HMAC_SLOT2));
	apdu.append((char)0x00);
	apdu.append((char)CHALLENGE_SIZE);
	apdu.append(challenge);
	QByteArray reply;
	bool ok = exchange(card, apdu, reply);
	wipe(apdu);
	if (!ok) {
		return STATUS_ERROR;
	}
	unsigned int sw = statusWord(reply);
	Status result;
	if (sw == 0x9000 && reply.size() == RESPONSE_SIZE + 2) {
		response = reply.left(RESPONSE_SIZE);
		result = STATUS_OK;
	} else if (sw == 0x9000 || (sw & 0xff00) == 0x6a00 || (sw & 0xff00) == 0x6d00) {
		// No answer data, or "not supported": the slot is empty or
		// holds something other than challenge-response.
		result = STATUS_SLOT_NOT_CONFIGURED;
	} else {
		result = STATUS_ERROR;
	}
	wipe(reply);
	return result;
}

} // namespace HwKey

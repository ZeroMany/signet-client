#include "unlockmemory.h"

#include <QCryptographicHash>
#include <QJsonObject>

#include "hwkey/loginkey.h"

namespace {
// Enough for a main and a spare Signet, their older salts and a few more.
const int MAX_KNOWN = 16;

QStringList compare(const UnlockMemory::Signet &expected, const UnlockMemory::Signet &now)
{
	QStringList reasons;
	if (expected.yubiKey && !now.yubiKey) {
		reasons << "It no longer asks for your YubiKey.";
	}
	if (now.log2N < expected.log2N) {
		reasons << QString("Its unlock time is %1, lower than the %2 it had before.")
			   .arg(now.log2N - 11).arg(expected.log2N - 11);
	}
	if (expected.yubiKey && now.yubiKey && now.challenge < expected.challenge) {
		reasons << "It uses the older YubiKey challenge, from before 1.0 Beta 1.";
	}
	return reasons;
}
}

bool UnlockMemory::describe(const QByteArray &hashfn, const QByteArray &salt, Signet *out)
{
	HwKey::ScryptParams scrypt;
	HwKey::Config cfg;
	if (salt.isEmpty() || !HwKey::parseHashfn(hashfn, scrypt, cfg)) {
		return false;
	}
	out->id = QString::fromLatin1(QCryptographicHash::hash(salt, QCryptographicHash::Sha256).toHex().left(16));
	out->yubiKey = cfg.required;
	out->log2N = (int)scrypt.log2N;
	out->challenge = cfg.required ? cfg.challenge : 0;
	return true;
}

QStringList UnlockMemory::weakerReasons(const QList<Signet> &known, const Signet &now)
{
	if (known.isEmpty()) {
		return QStringList();
	}
	Signet strongest;
	for (const Signet &s : known) {
		if (s.id == now.id) {
			return compare(s, now);
		}
		strongest.yubiKey = strongest.yubiKey || s.yubiKey;
		strongest.log2N = qMax(strongest.log2N, s.log2N);
		strongest.challenge = qMax(strongest.challenge, s.challenge);
	}
	return compare(strongest, now);
}

void UnlockMemory::remember(QList<Signet> &known, const Signet &now, const QString &replacesId)
{
	for (int i = known.size() - 1; i >= 0; i--) {
		if (known.at(i).id == now.id || (!replacesId.isEmpty() && known.at(i).id == replacesId)) {
			known.removeAt(i);
		}
	}
	known.prepend(now); // newest first
	while (known.size() > MAX_KNOWN) {
		known.removeLast();
	}
}

QJsonArray UnlockMemory::toJson(const QList<Signet> &known)
{
	QJsonArray array;
	for (const Signet &s : known) {
		QJsonObject o;
		o.insert("id", s.id);
		o.insert("yubiKey", s.yubiKey);
		o.insert("unlockTime", s.log2N - 11);
		o.insert("challenge", s.challenge);
		array.append(o);
	}
	return array;
}

QList<UnlockMemory::Signet> UnlockMemory::fromJson(const QJsonArray &array)
{
	QList<Signet> known;
	for (const QJsonValue &v : array) {
		QJsonObject o = v.toObject();
		Signet s;
		s.id = o.value("id").toString();
		s.yubiKey = o.value("yubiKey").toBool();
		s.log2N = o.value("unlockTime").toInt() + 11;
		s.challenge = o.value("challenge").toInt();
		if (s.id.isEmpty() || s.log2N < 11 || s.log2N > 11 + 20) {
			continue;
		}
		known.append(s);
		if (known.size() == MAX_KNOWN) {
			break;
		}
	}
	return known;
}

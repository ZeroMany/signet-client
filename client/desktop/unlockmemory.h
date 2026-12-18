#ifndef UNLOCKMEMORY_H
#define UNLOCKMEMORY_H

#include <QByteArray>
#include <QJsonArray>
#include <QList>
#include <QString>
#include <QStringList>

//
// Remembers how each Signet unlocks (security review N13, fix A6).
//
// Before an unlock, a Signet tells the app how to turn the password into
// a login key: with or without the YubiKey, and how much password
// scrambling ("unlock time"). A fake or tampered Signet could say "password
// only" or "unlock time 4" to get an easily cracked form of the password.
// So the app remembers what it saw and warns when a Signet suddenly asks
// for less, before anything is sent to it.
//
// The note is in config.json with the other settings. It holds no secret:
// only a short fingerprint of each Signet's salt (the random value the
// Signet gives to anyone, and that a backup carries along, so a Signet
// restored from a backup is recognised), whether it uses the YubiKey, its
// unlock time and its YubiKey challenge recipe. Deleting config.json only
// forgets it: the next unlock writes it again, and backups and restores
// never depend on it.
//
namespace UnlockMemory
{
	struct Signet {
		QString id;         // fingerprint of the salt
		bool yubiKey = false;
		int log2N = 0;      // unlock time + 11
		int challenge = 0;  // HwKey::ChallengeRecipe; 0 without a YubiKey
	};

	// What the device's settings say. False if they can't be read (the
	// unlock itself then refuses them).
	bool describe(const QByteArray &hashfn, const QByteArray &salt, Signet *out);

	// Why `now` is weaker than expected, one sentence per reason, or an
	// empty list if it isn't. A Signet seen before is compared with what it
	// had then. A Signet not seen before (a new salt, for example after a
	// challenge refresh on the phone) is compared with the strongest
	// settings of every Signet seen on this computer.
	QStringList weakerReasons(const QList<Signet> &known, const Signet &now);

	// Notes `now`. `replacesId`, if set, is the Signet's id before this
	// app changed its settings; that entry goes, since its salt is gone.
	void remember(QList<Signet> &known, const Signet &now, const QString &replacesId = QString());

	QJsonArray toJson(const QList<Signet> &known);
	QList<Signet> fromJson(const QJsonArray &array);
}

#endif // UNLOCKMEMORY_H

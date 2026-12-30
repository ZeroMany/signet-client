#ifndef LOCALSETTINGS_H
#define LOCALSETTINGS_H

#include <QList>
#include <QVector>
#include <QMap>
#include <QString>
#include <QDateTime>
#include <QJsonObject>

#include "backupseal.h"
#include "unlockmemory.h"

extern "C" {
#include "signetdev/host/signetdev.h"
}

typedef QVector<struct signetdev_key> keyboardLayout;

struct localSettings {
	// The folder of the last backup. "Back up now" starts there.
	QString localBackupPath;
	// The last backup made by this app: when, and to which file.
	QDateTime lastBackup;
	QString lastBackupFile;
	QMap<QString, keyboardLayout> keyboardLayouts;
	QString activeKeyboardLayout;
	QByteArray windowGeometry;
	bool minimizeToTray;
	// Log out after this many minutes without using the app (0 = never)
	int autoLockMinutes;
	// Offer to refresh the YubiKey challenge after unlocking once this
	// many days have passed since the last refresh (0 = never).
	int challengeRefreshDays;
	// When the challenge was last refreshed from this computer (or the
	// YubiKey or password last changed). Only a date: nothing from the
	// Signet or the YubiKey is saved.
	QDateTime lastChallengeRefresh;
	// The sidebar's width, in pixels at 100% screen scaling.
	int sidebarWidth;
	// Entries pinned to the top of the list, by their id on the Signet.
	QList<int> pinnedEntries;
	// The accent color picked in Settings, like "#E3B65C". A new
	// install starts with the first one, the green of the app's icon.
	QString accentColor;
	QString theme;  // "dark", "light" or "system"
	// Smaller rows in the list of entries.
	bool compactList;
	// How each Signet seen here unlocks, newest first (see unlockmemory.h).
	QList<UnlockMemory::Signet> knownSignets;
	// Sealed backups (see backupseal.h): the padlock new backups are
	// sealed with. Mode MODE_OFF: not sealed.
	BackupSeal::Padlock backupSeal;
	// The "sealBackups" setting as found, when it couldn't be read. It is
	// saved back unchanged until sealing is set up again, and backups ask
	// before they are made unsealed.
	QJsonObject backupSealDamaged;
};

#endif // LOCALSETTINGS_H

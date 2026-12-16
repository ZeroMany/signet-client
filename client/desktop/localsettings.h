#ifndef LOCALSETTINGS_H
#define LOCALSETTINGS_H

#include <QList>
#include <QVector>
#include <QMap>
#include <QString>
#include <QDateTime>

extern "C" {
#include "signetdev/host/signetdev.h"
}

typedef QVector<struct signetdev_key> keyboardLayout;

struct localSettings {
	bool localBackups;
	QString localBackupPath;
	int localBackupInterval;
	bool removableBackups;
	QString removableBackupPath;
	QString removableBackupVolume;
	int removableBackupInterval;
	QDateTime lastRemoveableBackup;
	// The last backup made by this app: when, to which file, and whether
	// it went to the USB drive of the automatic backups.
	QDateTime lastBackup;
	QString lastBackupFile;
	bool lastBackupRemovable;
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
	// The accent color picked in Settings, like "#E3B65C" (empty: the
	// first one, Brass).
	QString accentColor;
	QString theme;  // "dark", "light" or "system"
	// Smaller rows in the list of entries.
	bool compactList;
};

#endif // LOCALSETTINGS_H

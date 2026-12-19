#ifndef SEALBACKUPS_H
#define SEALBACKUPS_H

#include <QPointer>

#include "backupseal.h"
#include "paneldialog.h"

class MainWindow;
class QLabel;
class QLineEdit;
namespace HwKey {
class LoginKeyBuilder;
}
namespace PageUi {
class Segmented;
class ToggleSwitch;
}
namespace EntryForm {
class ChoiceBox;
}

//
// Device and backups, Seal backups: Off, YubiKey or Backup code (see
// backupseal.h). Only the padlock is saved, in config.json.
//
class SealBackupsDialog : public PanelDialog
{
	Q_OBJECT
public:
	explicit SealBackupsDialog(MainWindow *mainWindow);
	~SealBackupsDialog() override;
	// One line on how new backups are sealed now, for this window and
	// Device and backups. damaged: the setting couldn't be read. *warn is
	// set when sealing needs setting up again.
	static QString stateText(const BackupSeal::Padlock &padlock, bool damaged, bool *warn = nullptr);
signals:
	void changed();
private slots:
	void updateVisibility();
	void apply();
	void touched(int status);
private:
	MainWindow *m_mainWindow;
	bool m_yubiKeyOffered;
	int m_slot;
	int m_padMode;
	PageUi::Segmented *m_mode;
	QLabel *m_note;
	QWidget *m_codeBox;
	EntryForm::ChoiceBox *m_codeChoice;
	QWidget *m_existingBox;
	QLineEdit *m_existing;
	QLabel *m_error;
	HwKey::LoginKeyBuilder *m_builder;
	QByteArray m_sealSalt;
	BackupSeal::Mode selectedMode() const;
	void save(const BackupSeal::Padlock &padlock, const QString &done);
	// Shows a new backup code once; true if the person wrote it down.
	bool showNewCode(const QByteArray &key);
};

//
// Restoring a sealed backup: says what's needed, asks for a YubiKey touch
// (or its recovery secret) or the backup code, and opens the file. Nothing
// is written to the Signet unless the whole file opens.
//
class OpenSealedBackupDialog : public PanelDialog
{
	Q_OBJECT
public:
	OpenSealedBackupDialog(const QByteArray &file, QWidget *parent);
	~OpenSealedBackupDialog() override;
	// The opened backup, after exec() returned Accepted.
	QByteArray takePlain();
	// "sealed with your YubiKey" or "sealed with a backup code".
	static QString sealedWith(const BackupSeal::Header &header);
private slots:
	void updateVisibility();
	void apply();
	void touched(int status);
private:
	QByteArray m_file;
	BackupSeal::Header m_header;
	QByteArray m_plain;
	PageUi::ToggleSwitch *m_useRecovery;
	QWidget *m_recoveryBox;
	QLineEdit *m_recovery;
	QLineEdit *m_code;
	QLabel *m_error;
	HwKey::LoginKeyBuilder *m_builder;
	bool tryKey(QByteArray &key);
};

#endif // SEALBACKUPS_H

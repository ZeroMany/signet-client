#ifndef HARDWAREKEYDIALOG_H
#define HARDWAREKEYDIALOG_H

#include <QDialog>
#include <QByteArray>

#include "paneldialog.h"
#include "signetapplication.h"

class QLabel;
class QLineEdit;
namespace PageUi {
class Segmented;
class ToggleSwitch;
}
class ButtonWaitDialog;
namespace EntryForm {
class ChoiceBox;
}
struct signetdevCmdRespInfo;

namespace HwKey {
class Rekey;
}

// Device menu -> "YubiKey...": turn the YubiKey requirement on, replace the
// key, or turn it off again. Every change needs the master password and
// the current YubiKey (or its recovery secret), and is confirmed by
// pressing the Signet's button.
class HardwareKeyDialog : public PanelDialog
{
	Q_OBJECT
public:
	// `refresh` preselects "Refresh the challenge" (Settings, Refresh now).
	explicit HardwareKeyDialog(QWidget *parent = nullptr, bool refresh = false);
	~HardwareKeyDialog() override;
signals:
	void abort();
	void saltChanged(); // the Signet now has a new salt (and challenge)
private slots:
	void updateVisibility();
	void apply();
	void keysReady(int status);
	void backupKeyNeeded();
	void buttonDialogFinished(int code);
	void signetdevCmdResp(signetdevCmdRespInfo info);
private:
	enum Action { ACTION_ENABLE, ACTION_REFRESH, ACTION_REPLACE, ACTION_DISABLE };
	Action currentAction() const;
	void setBusy(bool busy);
	void showError(int status);
	void styleRecoveryInputs();

	bool m_enabledNow;
	int m_slotNow;
	int m_padModeNow;

	QLineEdit *m_password;
	QLabel *m_passwordError;
	QWidget *m_currentBox;
	PageUi::ToggleSwitch *m_useRecovery;
	QWidget *m_currentRecoveryBox;
	QLineEdit *m_currentRecovery;
	QWidget *m_actionBox;
	PageUi::Segmented *m_action;  // Refresh, Switch key, Turn off
	QLabel *m_actionNote;
	QWidget *m_refreshCheckRow;
	PageUi::ToggleSwitch *m_refreshCheckBackup;
	QWidget *m_newBox;
	EntryForm::ChoiceBox *m_slot;
	EntryForm::ChoiceBox *m_proof;
	QWidget *m_proofSecretBox;
	QLineEdit *m_proofSecretEdit;
	QLabel *m_working;
	ThemeButton *m_applyButton;

	HwKey::Rekey *m_rekey;
	ButtonWaitDialog *m_buttonDialog;
	int m_signetdevCmdToken;
	Action m_pendingAction;
	QByteArray m_newHashfn;
	QByteArray m_newSalt;
};

#endif

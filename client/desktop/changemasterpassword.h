#ifndef CHANGEMASTERPASSWORD_H
#define CHANGEMASTERPASSWORD_H

#include <QDialog>
#include <QString>

#include "paneldialog.h"
#include "signetapplication.h"

class CommThread;
class QLabel;
class QLineEdit;
class ButtonWaitDialog;
class QPushButton;
struct signetdevCmdRespInfo;
namespace EntryForm {
class ChoiceBox;
}
namespace HwKey {
class Rekey;
}

//
// Change master password: the current password, the new one twice and
// how hard the new keys are to work out. The Signet keeps the vault;
// only the password that opens it changes.
//
class ChangeMasterPassword : public PanelDialog
{
	Q_OBJECT
	QLabel *m_newPasswordWarningMessage;
	QLabel *m_oldPasswordWarningMessage;
	QLabel *m_generatingKeys;
	QLineEdit *m_oldPasswordEdit;
	QLineEdit *m_newPasswordEdit;
	QLineEdit *m_newPasswordRepeatEdit;
	ButtonWaitDialog *m_buttonDialog;
	ThemeButton *m_changePasswordBtn;
	HwKey::Rekey *m_rekey;
	QByteArray m_newHashfn;
	QByteArray m_newSalt;
	int m_signetdevCmdToken;
	QLabel *m_securityLevelComment;
	EntryForm::ChoiceBox *m_authSecurityLevel;
	bool m_busy;
	void setInputsEnabled(bool enabled);
public:
	ChangeMasterPassword(QWidget *parent = 0);
	virtual ~ChangeMasterPassword();
signals:
	void abort();
	void saltChanged(); // the Signet now has a new salt (and challenge)
	void passwordChanged();
public slots:
	void signetdevCmdResp(signetdevCmdRespInfo info);
	void keysReady(int status);
	void changePasswordFinished(int);
	void changePasswordUi();
	void newPasswordTextEdited(QString);
	void oldPasswordTextEdited(QString);
private slots:
	void updateButton();
};

#endif // CHANGEMASTERPASSWORD_H

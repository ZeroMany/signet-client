#ifndef RESET_DEVICE_H
#define RESET_DEVICE_H

#include <QWidget>
#include <QLineEdit>
#include <QDialog>
#include <QProgressBar>
#include <QMessageBox>
#include "paneldialog.h"
#include "signetapplication.h"

class QLabel;
class CommThread;
class KeyGeneratorThread;
namespace EntryForm {
class ChoiceBox;
}

struct signetdevCmdRespInfo;

//
// Reset (erase everything and start over) and first-time set up: a new
// master password and unlock time, then the Signet erases itself and
// gathers random data, with a bar for each.
//
class ResetDevice : public PanelDialog
{
	Q_OBJECT
public:
	explicit ResetDevice(bool destructive, QWidget *parent = nullptr);
private:
	QDialog *m_buttonPrompt;
	QLabel *m_warningMessage;
	QLineEdit *m_passwordEdit_1;
	QLineEdit *m_passwordEdit_2;
	QWidget *m_form;
	QWidget *m_progress;
	QLabel *m_doneText;
	QLabel *m_generatingKeyLabel;
	QLabel *m_passwordWarningMessage;
	QLabel *m_writeProgressLabel;
	QProgressBar *m_writeProgressBar;
	QLabel *m_randomDataProgressLabel;
	QProgressBar *m_randomDataProgressBar;
	QString m_passwd;
	ThemeButton *m_resetButton;
	KeyGeneratorThread *m_keyGenerator;
	QLabel *m_securityLevelComment;
	EntryForm::ChoiceBox *m_authSecurityLevel;
	bool m_finished;
	void setInputsEnabled(bool enabled);
	void styleBars();

	int m_signetdevCmdToken;
	bool m_destructive;
signals:
	void abort();
	void enterDeviceState(int);
public slots:
	void signetdevCmdResp(signetdevCmdRespInfo info);
	void signetdevGetProgressResp(signetdevCmdRespInfo info, signetdev_get_progress_resp_data data);
	void resetDeviceFinalize();
	void keyGenerated();
	void resetButtonPromptFinished(int);
	void passwordTextChanged(QString);
	void updateButton();
	void reset();
};

#endif // RESET_DEVICE_H

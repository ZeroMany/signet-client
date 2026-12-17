#ifndef CLEARTEXTPASSWORDEDITOR_H
#define CLEARTEXTPASSWORDEDITOR_H

#include <QObject>
#include <QWidget>
#include <QDialog>

class QLabel;
class QLineEdit;
extern "C" {
#include "signetdev/host/signetdev.h"
}

class ButtonWaitDialog;
#include "paneldialog.h"
#include "signetapplication.h"

//
// One password slot: its name and the password the Signet types.
// Save writes it to the Signet (one press of its button).
//
class cleartextPasswordEditor : public PanelDialog
{
	Q_OBJECT
	QLineEdit *m_nameEdit;
	QLineEdit *m_passwordEdit;
	ThemeButton *m_generateButton;
	QLabel *m_error;
	ThemeButton *m_saveButton;
	int m_index;
	struct cleartext_pass *m_pass;
	struct cleartext_pass m_passNext;
	int m_signetdevCmdToken;
	int m_randToken;
	ButtonWaitDialog *m_buttonWaitDialog;
	bool m_changesMade;

	void closeEvent(QCloseEvent *event);
public:
	cleartextPasswordEditor(int index, struct cleartext_pass *p, QWidget *parent = NULL);
private slots:
	void edited();
	void savePressed();
	void generate();
	void buttonWaitFinished(int);
	void signetdevCmdResp(struct signetdevCmdRespInfo info);
	void signetdevGetRandBits(signetdevCmdRespInfo info, QByteArray block);
	void saveOnCloseDialogFinished(int rc);
};

#endif // CLEARTEXTPASSWORDEDITOR_H

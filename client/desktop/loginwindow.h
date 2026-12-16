#ifndef LOGINWINDOW_H
#define LOGINWINDOW_H

#include <QPointer>
#include <QTimer>
#include "signetapplication.h"
#include "unlockpage.h"

class QLabel;
class ThemeButton;
class MainWindow;
class ButtonWaitWidget;

namespace HwKey {
class LoginKeyBuilder;
}

struct signetdevCmdRespInfo;

//
// "Unlock your Signet": the master password (and the YubiKey or the
// recovery secret, if this Signet needs one), then the YubiKey touch and
// the button press, each shown in the same card.
//
class LoginWindow : public UnlockPage
{
	Q_OBJECT
	enum Mode {
		PasswordMode,
		TouchMode,   // touch the YubiKey
		ButtonMode   // press the Signet's button
	};
	MainWindow *m_parent;
	UnlockSteps *m_steps;
	UnlockArt *m_art;
	QWidget *m_passwordPanel;
	QLabel *m_intro;
	UnlockField *m_password;
	QLabel *m_error;
	QWidget *m_recoveryBox;
	UnlockField *m_recovery;
	ThemeButton *m_loginButton;
	QWidget *m_keyNote;
	QLabel *m_keyNoteText;
	LinkButton *m_recoveryLink;
	UnlockWaitPanel *m_waitPanel;
	QTimer m_touchTimer;
	int m_touchLeft;
	QPointer<ButtonWaitWidget> m_buttonWait;
	HwKey::LoginKeyBuilder *m_keyBuilder;
	Mode m_mode;
	bool m_useRecovery;
	bool m_loggingIn;
	bool m_preparingLogin;
	bool m_hwKeyRequired;
	int m_hwKeySlot;
	// Copy of the login key, kept only from sending it until the Signet
	// answers, and only when a YubiKey challenge refresh is due.
	QByteArray m_refreshKey;
	int m_signetdevCmdToken;
	void showEvent(QShowEvent *event) override;
	void setMode(Mode mode);
	void showError(const QString &text);
	void updateWidgetState();
	void updateHardwareKeyInfo();
	void updateTexts();
	void clearInputs();
public:
	explicit LoginWindow(MainWindow *parent);
	~LoginWindow();
	// The steps this Signet takes to unlock, like Password, YubiKey and
	// Signet button.
	QStringList stepLabels() const;
	// True from Unlock until the Signet answers.
	bool isUnlocking() const
	{
		return m_loggingIn;
	}
	// Puts the cursor in the master password field (after something that
	// was over the card closes).
	void focusField();
	// The button press for unlocking is shown in this card. The widget
	// returned keeps the time; it stays hidden.
	ButtonWaitWidget *beginButtonWait(const QString &action, bool longPress);
	void endButtonWait();
signals:
	void abort();
	void enterDeviceState(int state);
public slots:
	void signetdevCmdResp(signetdevCmdRespInfo info);
	void keyGenerated(int status);
	void doLogin(void);
	void passwordTextEdited(QString);
private slots:
	void buttonWaitFinished();
	void toggleRecovery();
	void touchNeeded(int slot);
	void touchAgain(int slot);
	void touchTick();
	void waitCancel();
};

#endif // LOGINWINDOW_H

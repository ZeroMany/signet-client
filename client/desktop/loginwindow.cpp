#include "loginwindow.h"
#include <QBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>

#include "buttonwaitwidget.h"
#include "signetapplication.h"
#include "theme.h"
#include "themebutton.h"
#include "hwkey/loginkey.h"
#include "hwkey/loginkeybuilder.h"

extern "C" {
#include "signetdev/host/signetdev.h"
};

#include "../desktop/mainwindow.h"

namespace {

// The YubiKey can wait about this long for a touch (see yubikeyhid.h).
const int kTouchSeconds = 15;

// A rounded gray row: "This Signet also needs your YubiKey (slot 1)."
class NoteRow : public QWidget
{
public:
	explicit NoteRow(QWidget *parent = nullptr) : QWidget(parent) {}
protected:
	void paintEvent(QPaintEvent *event) override
	{
		Q_UNUSED(event);
		QPainter p(this);
		p.setRenderHint(QPainter::Antialiasing);
		p.setPen(Qt::NoPen);
		p.setBrush(Theme::colors().inset);
		p.drawRoundedRect(QRectF(rect()), Theme::px(12), Theme::px(12));
	}
};

QLabel *fieldLabel(const QString &text)
{
	QLabel *l = new QLabel(text);
	Theme::styleLabel(l, 13, 600, Theme::colors().buttonText);
	return l;
}

}

LoginWindow::LoginWindow(MainWindow *parent) : UnlockPage(parent),
	m_parent(parent),
	m_touchLeft(kTouchSeconds),
	m_mode(PasswordMode),
	m_useRecovery(false),
	m_loggingIn(false),
	m_preparingLogin(false),
	m_hwKeyRequired(false),
	m_hwKeySlot(0),
	m_signetdevCmdToken(-1)
{
	const Theme::Palette &c = Theme::colors();
	m_keyBuilder = new HwKey::LoginKeyBuilder(this);

	SignetApplication *app = SignetApplication::get();

	connect(m_keyBuilder, SIGNAL(finished(int)), this, SLOT(keyGenerated(int)));
	connect(m_keyBuilder, SIGNAL(touchNeeded(int)), this, SLOT(touchNeeded(int)));
	connect(m_keyBuilder, SIGNAL(touchAgain(int)), this, SLOT(touchAgain(int)));
	connect(app, SIGNAL(signetdevCmdResp(signetdevCmdRespInfo)),
		this, SLOT(signetdevCmdResp(signetdevCmdRespInfo)));
	m_touchTimer.setInterval(1000);
	connect(&m_touchTimer, SIGNAL(timeout()), this, SLOT(touchTick()));

	m_steps = new UnlockSteps();
	body()->addWidget(m_steps);
	m_art = new UnlockArt(UnlockArt::Signet);
	body()->addWidget(m_art);

	// The password, and the recovery secret if the YubiKey isn't at hand.
	m_passwordPanel = new QWidget();
	QVBoxLayout *form = new QVBoxLayout(m_passwordPanel);
	form->setContentsMargins(0, 0, 0, 0);
	form->setSpacing(Theme::px(16));

	QVBoxLayout *words = new QVBoxLayout();
	words->setSpacing(Theme::px(6));
	words->addWidget(titleLabel("Unlock your Signet", Qt::AlignLeft));
	m_intro = textLabel(QString(), Qt::AlignLeft);
	words->addWidget(m_intro);
	form->addLayout(words);

	QVBoxLayout *passwordBox = new QVBoxLayout();
	passwordBox->setSpacing(Theme::px(7));
	QLabel *passwordLabel = fieldLabel("Master password");
	m_password = new UnlockField(UnlockField::Password);
	m_password->edit()->setAccessibleName("Master password");
	passwordLabel->setBuddy(m_password->edit());
	m_error = new QLabel();
	Theme::styleLabel(m_error, 13, 500, c.danger);
	m_error->setWordWrap(true);
	m_error->hide();
	passwordBox->addWidget(passwordLabel);
	passwordBox->addWidget(m_password);
	passwordBox->addWidget(m_error);
	form->addLayout(passwordBox);

	m_recoveryBox = new QWidget();
	QVBoxLayout *recoveryLayout = new QVBoxLayout(m_recoveryBox);
	recoveryLayout->setContentsMargins(0, 0, 0, 0);
	recoveryLayout->setSpacing(Theme::px(7));
	QLabel *recoveryLabel = fieldLabel("Recovery secret");
	m_recovery = new UnlockField(UnlockField::Code);
	m_recovery->edit()->setEchoMode(QLineEdit::Password);
	m_recovery->edit()->setPlaceholderText(QString("40 characters, 0\u20139 and a\u2013f"));
	m_recovery->edit()->setAccessibleName("Recovery secret");
	recoveryLabel->setBuddy(m_recovery->edit());
	QLabel *recoveryHint = new QLabel("It was shown to you once, when you turned on the YubiKey.");
	Theme::styleLabel(recoveryHint, 12, 400, c.textSoft);
	recoveryHint->setWordWrap(true);
	recoveryLayout->addWidget(recoveryLabel);
	recoveryLayout->addWidget(m_recovery);
	recoveryLayout->addWidget(recoveryHint);
	m_recoveryBox->hide();
	form->addWidget(m_recoveryBox);

	m_loginButton = new ThemeButton("Unlock", ThemeButton::Primary);
	m_loginButton->setMetrics(48, 12, 15, 16);
	m_loginButton->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	form->addWidget(m_loginButton);

	// Shown only when this Signet needs a YubiKey too.
	m_keyNote = new NoteRow();
	QHBoxLayout *noteLayout = new QHBoxLayout(m_keyNote);
	noteLayout->setContentsMargins(Theme::px(14), Theme::px(12), Theme::px(14), Theme::px(12));
	noteLayout->setSpacing(Theme::px(10));
	QLabel *keyIcon = new QLabel();
	Theme::setIconPixmap(keyIcon, "yubikey", c.textSoft, 22);
	keyIcon->setStyleSheet("background: transparent");
	m_keyNoteText = new QLabel();
	Theme::styleLabel(m_keyNoteText, 13, 400, c.buttonText);
	m_keyNoteText->setWordWrap(true);
	m_recoveryLink = new LinkButton(QString());
	noteLayout->addWidget(keyIcon, 0, Qt::AlignVCenter);
	noteLayout->addWidget(m_keyNoteText, 1);
	noteLayout->addWidget(m_recoveryLink, 0, Qt::AlignVCenter);
	m_keyNote->hide();
	form->addWidget(m_keyNote);
	body()->addWidget(m_passwordPanel);

	// The YubiKey touch and the button press.
	m_waitPanel = new UnlockWaitPanel();
	m_waitPanel->hide();
	body()->addWidget(m_waitPanel);

	connect(m_loginButton, SIGNAL(clicked()), this, SLOT(doLogin()));
	connect(m_password->edit(), SIGNAL(returnPressed()), this, SLOT(doLogin()));
	connect(m_recovery->edit(), SIGNAL(returnPressed()), this, SLOT(doLogin()));
	connect(m_password->edit(), SIGNAL(textEdited(QString)), this, SLOT(passwordTextEdited(QString)));
	connect(m_recovery->edit(), SIGNAL(textEdited(QString)), this, SLOT(passwordTextEdited(QString)));
	connect(m_recoveryLink, SIGNAL(clicked()), this, SLOT(toggleRecovery()));
	connect(m_waitPanel, SIGNAL(cancelRequested()), this, SLOT(waitCancel()));

	updateHardwareKeyInfo();
	setMode(PasswordMode);
}

LoginWindow::~LoginWindow()
{
	m_preparingLogin = false;
	m_loggingIn = false;
	m_keyBuilder->cancel();
	HwKey::wipe(m_refreshKey);
}

QStringList LoginWindow::stepLabels() const
{
	QStringList labels;
	labels << "Password";
	if (m_hwKeyRequired) {
		labels << (m_useRecovery ? "Recovery secret" : "YubiKey");
	}
	labels << "Signet button";
	return labels;
}

void LoginWindow::updateHardwareKeyInfo()
{
	HwKey::ScryptParams scrypt;
	HwKey::Config cfg;
	QByteArray hashfn = SignetApplication::get()->getHashfn();
	// If the settings are damaged, the unlock attempt reports it.
	HwKey::parseHashfn(hashfn, scrypt, cfg);
	m_hwKeyRequired = cfg.required || (!hashfn.isEmpty() &&
					   (unsigned char)hashfn.at(0) == HwKey::HASHFN_SCRYPT_YUBIKEY);
	m_hwKeySlot = cfg.slot;
	if (!m_hwKeyRequired) {
		m_useRecovery = false;
	}
	updateTexts();
}

void LoginWindow::updateTexts()
{
	if (!m_hwKeyRequired) {
		m_intro->setText("Enter your master password, then press the button on your Signet.");
	} else if (m_useRecovery) {
		m_intro->setText("Enter your master password and your recovery secret, then press the button "
				 "on your Signet.");
	} else {
		m_intro->setText("Enter your master password. Next you\u2019ll touch your YubiKey, then press "
				 "the button on your Signet.");
	}
	m_keyNote->setVisible(m_hwKeyRequired);
	m_recoveryBox->setVisible(m_hwKeyRequired && m_useRecovery);
	if (m_useRecovery) {
		m_keyNoteText->setText("Using your recovery secret instead of the YubiKey.");
		m_recoveryLink->setText("Use my YubiKey");
	} else {
		m_keyNoteText->setText(QString("This Signet also needs your YubiKey%1.")
				       // No-break spaces keep "YubiKey (slot 1)" on one line.
				       .arg(m_hwKeySlot ? QString("\u00a0(slot\u00a0%1)").arg(m_hwKeySlot) : QString()));
		m_recoveryLink->setText("I don\u2019t have it");
	}
	m_recoveryLink->updateGeometry();
	if (!m_recoveryBox->isVisible()) {
		m_recovery->edit()->clear();
	}
	int step = 0;
	if (m_mode == TouchMode) {
		step = 1;
	} else if (m_mode == ButtonMode) {
		step = stepLabels().size() - 1;
	}
	m_steps->setSteps(stepLabels(), step);
}

void LoginWindow::toggleRecovery()
{
	if (m_loggingIn) {
		return;
	}
	m_useRecovery = !m_useRecovery && m_hwKeyRequired;
	updateTexts();
	if (m_useRecovery) {
		if (m_password->edit()->text().isEmpty()) {
			m_password->edit()->setFocus();
		} else {
			m_recovery->edit()->setFocus();
		}
	}
}

void LoginWindow::setMode(Mode mode)
{
	m_mode = mode;
	bool waiting = mode != PasswordMode;
	if (mode != TouchMode) {
		m_touchTimer.stop();
	}
	m_passwordPanel->setVisible(!waiting);
	m_waitPanel->setVisible(waiting);
	switch (mode) {
	case PasswordMode:
		m_art->setKind(UnlockArt::Signet);
		break;
	case TouchMode:
		m_art->setKind(UnlockArt::YubiKeyWaiting);
		break;
	case ButtonMode:
		m_art->setKind(UnlockArt::SignetWaiting);
		m_waitPanel->setText("Press the button on your Signet",
				     "Its light blinks while it waits. One short press is enough.");
		break;
	}
	updateTexts();
	if (!waiting && isVisible()) {
		m_password->edit()->setFocus();
	}
}

void LoginWindow::touchNeeded(int slot)
{
	if (!m_loggingIn) {
		return;
	}
	m_waitPanel->setText("Touch your YubiKey",
			     QString("It\u2019s blinking now (slot %1). Touch it once. If your finger was already "
				     "resting on it, lift it and touch again.").arg(slot));
	m_touchLeft = kTouchSeconds;
	m_waitPanel->setTotal(kTouchSeconds);
	m_touchTimer.start();
	setMode(TouchMode);
}

void LoginWindow::touchAgain(int slot)
{
	if (m_mode != TouchMode) {
		return;
	}
	m_waitPanel->setText("Touch your YubiKey again",
			     QString("That came back too quickly to be a fresh touch. Lift your finger, and when "
				     "the YubiKey blinks again (slot %1), touch it once.").arg(slot));
	m_touchLeft = kTouchSeconds;
	m_waitPanel->setTotal(kTouchSeconds);
	m_touchTimer.start();
}

void LoginWindow::touchTick()
{
	m_touchLeft = qMax(0, m_touchLeft - 1);
	m_waitPanel->setLeft(m_touchLeft);
	if (!m_touchLeft) {
		// The YubiKey gives up by itself and the unlock reports it.
		m_touchTimer.stop();
	}
}

void LoginWindow::waitCancel()
{
	if (m_mode == TouchMode) {
		m_keyBuilder->cancel();
	} else if (m_mode == ButtonMode && m_buttonWait) {
		m_buttonWait->cancel();
	}
}

ButtonWaitWidget *LoginWindow::beginButtonWait(const QString &action, bool longPress)
{
	if (m_buttonWait) {
		m_buttonWait->deleteLater();
	}
	m_buttonWait = new ButtonWaitWidget(action, longPress, this);
	m_buttonWait->hide();
	m_waitPanel->setTotal(m_buttonWait->timeLeft());
	connect(m_buttonWait, &ButtonWaitWidget::timeLeftChanged, m_waitPanel, &UnlockWaitPanel::setLeft);
	setMode(ButtonMode);
	return m_buttonWait;
}

void LoginWindow::endButtonWait()
{
	if (m_buttonWait) {
		m_buttonWait->deleteLater();
		m_buttonWait = nullptr;
	}
}

void LoginWindow::showError(const QString &text)
{
	m_error->setText(text);
	m_error->setVisible(!text.isEmpty());
	m_password->setError(!text.isEmpty());
	m_recovery->setError(!text.isEmpty() && m_useRecovery);
}

void LoginWindow::clearInputs()
{
	m_password->edit()->setText("");
	m_recovery->edit()->setText("");
}

void LoginWindow::keyGenerated(int status)
{
	QByteArray key = m_keyBuilder->takeKey();
	if (!m_loggingIn || !m_preparingLogin) {
		HwKey::wipe(key);
		return;
	}
	m_preparingLogin = false;

	if (status != HwKey::STATUS_OK || key.isEmpty()) {
		HwKey::wipe(key);
		m_loggingIn = false;
		updateWidgetState();
		setMode(PasswordMode);
		if (status == HwKey::STATUS_CANCELED) {
			// The user chose to stop; no need for a message.
			return;
		}
		if (status == HwKey::STATUS_OK) {
			status = HwKey::STATUS_ERROR;
		}
		QString message = HwKey::statusMessage((HwKey::Status)status, m_hwKeySlot);
		if (status == HwKey::STATUS_BAD_SETTINGS || status == HwKey::STATUS_WEAK_SETTINGS) {
			SignetApplication::messageBoxError(QMessageBox::Critical, "Unlock", message, this);
		} else {
			showError(message);
		}
		return;
	}

	updateWidgetState();
	HwKey::wipe(m_refreshKey);
	if (m_hwKeyRequired && !m_useRecovery && m_parent->challengeRefreshDue()) {
		// Needed for the refresh offered right after this unlock.
		m_refreshKey = QByteArray(key.constData(), key.size());
	}
	ButtonWaitWidget *w = m_parent->beginButtonWait("unlock your Signet", false);
	connect(w, SIGNAL(timeout()), this, SLOT(buttonWaitFinished()));
	connect(w, SIGNAL(canceled()), this, SLOT(buttonWaitFinished()));
	::signetdev_login(NULL, &m_signetdevCmdToken,
			  (u8 *)key.data(), key.length(), 0);
	// signetdev_login copies the key into its own message.
	HwKey::wipe(key);
}

void LoginWindow::buttonWaitFinished()
{
	HwKey::wipe(m_refreshKey);
	m_loggingIn = false;
	m_preparingLogin = false;
	clearInputs();
	updateWidgetState();
	setMode(PasswordMode);
}

void LoginWindow::updateWidgetState()
{
	m_loginButton->setEnabled(!m_loggingIn);
	m_loginButton->setText(m_preparingLogin ? "Unlocking\u2026" : "Unlock");
	m_password->edit()->setEnabled(!m_loggingIn);
	m_recovery->edit()->setEnabled(!m_loggingIn);
	m_recoveryLink->setEnabled(!m_loggingIn);
}

void LoginWindow::showEvent(QShowEvent *event)
{
	UnlockPage::showEvent(event);
	updateHardwareKeyInfo();
	focusField();
}

void LoginWindow::focusField()
{
	if (m_mode == PasswordMode) {
		m_password->edit()->setFocus();
	}
}

void LoginWindow::passwordTextEdited(QString)
{
	showError(QString());
}

void LoginWindow::doLogin()
{
	if (m_loggingIn) {
		return;
	}
	updateHardwareKeyInfo();
	QByteArray secret;
	if (m_hwKeyRequired && m_useRecovery) {
		QString text = m_recovery->edit()->text();
		bool ok = HwKey::parseSecret(text, secret);
		HwKey::wipe(text);
		if (!ok) {
			showError(HwKey::statusMessage(HwKey::STATUS_BAD_SECRET));
			m_recovery->setError(true);
			m_password->setError(false);
			m_recovery->edit()->setFocus();
			return;
		}
	}
	// A Signet that suddenly asks for less (no YubiKey, a lower unlock
	// time) is stopped here, before anything is sent to it (fix A6).
	if (!m_parent->confirmUnlockSettings("Unlock", this)) {
		HwKey::wipe(secret);
		return;
	}
	m_loggingIn = true;
	m_preparingLogin = true;
	showError(QString());
	updateWidgetState();
	SignetApplication *app = SignetApplication::get();
	m_keyBuilder->start(m_password->edit()->text(), app->getHashfn(), app->getSalt(),
			    app->getKeyLength(), secret);
	HwKey::wipe(secret);
}

void LoginWindow::signetdevCmdResp(signetdevCmdRespInfo info)
{
	if (info.token != m_signetdevCmdToken) {
		return;
	}
	m_signetdevCmdToken = -1;

	int resp_code = info.resp_code;

	m_parent->endButtonWait();

	m_loggingIn = false;
	m_preparingLogin = false;
	updateWidgetState();

	if (resp_code == OKAY && !m_refreshKey.isEmpty()) {
		QString password = m_password->edit()->text();
		m_parent->setPendingChallengeRefresh(password, m_refreshKey);
		HwKey::wipe(password);
	}
	HwKey::wipe(m_refreshKey);

	switch (resp_code) {
	case OKAY:
		m_parent->rememberUnlockedSignet();
		m_parent->setUnlockSteps(stepLabels());
		clearInputs();
		m_useRecovery = false;
		emit enterDeviceState(SignetApplication::STATE_LOGGED_IN_LOADING_ACCOUNTS);
		break;
	case BAD_PASSWORD:
		setMode(PasswordMode);
		// The Signet can't tell which part was wrong.
		showError(m_hwKeyRequired ?
			  "Incorrect master password, or not the right YubiKey or recovery secret." :
			  "Incorrect master password.");
		clearInputs();
		m_password->edit()->setFocus();
		break;
	case BUTTON_PRESS_CANCELED:
	case BUTTON_PRESS_TIMEOUT:
		setMode(PasswordMode);
		clearInputs();
		break;
	case SIGNET_ERROR_DISCONNECT:
	case SIGNET_ERROR_QUIT:
		break;
	default:
		abort();
		return;
	}
}

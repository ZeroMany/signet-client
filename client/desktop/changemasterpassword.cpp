#include "changemasterpassword.h"

extern "C" {
#include "signetdev/host/signetdev.h"
};

#include <QLineEdit>
#include <QBoxLayout>
#include <QLabel>
#include "buttonwaitdialog.h"
#include "signetapplication.h"
#include "entryform.h"
#include "theme.h"

#include "mainwindow.h"
#include "touchprompt.h"
#include "hwkey/loginkey.h"
#include "hwkey/rekey.h"

ChangeMasterPassword::ChangeMasterPassword(QWidget *parent) :
	PanelDialog("Change master password", "lock",
		    "Your vault stays as it is. Only the password that opens it changes.", parent),
	m_newPasswordWarningMessage(nullptr),
	m_oldPasswordWarningMessage(nullptr),
	m_oldPasswordEdit(nullptr),
	m_newPasswordEdit(nullptr),
	m_newPasswordRepeatEdit(nullptr),
	m_buttonDialog(nullptr),
	m_signetdevCmdToken(-1),
	m_busy(false)
{
	m_rekey = new HwKey::Rekey(this);
	connect(m_rekey, SIGNAL(finished(int)), this, SLOT(keysReady(int)));
	HwKey::Rekey *rekey = m_rekey;
	TouchPrompt::attach(m_rekey->builder(), this, "Change master password",
			    [rekey]() { return rekey->stepDescription(); });

	SignetApplication *app = SignetApplication::get();

	connect(app, SIGNAL(signetdevCmdResp(signetdevCmdRespInfo)), this,
		SLOT(signetdevCmdResp(signetdevCmdRespInfo)));

	setWindowModality(Qt::WindowModal);

	m_oldPasswordEdit = addInput("Current password", true);
	m_oldPasswordWarningMessage = addError();
	addSpacing(9);
	m_newPasswordEdit = addInput("New password", true);
	addStrengthMeter(m_newPasswordEdit);
	addSpacing(9);
	m_newPasswordRepeatEdit = addInput("New password again", true);
	m_newPasswordWarningMessage = addError();
	addSpacing(9);

	{
		HwKey::ScryptParams scrypt;
		HwKey::Config cfg;
		bool known = HwKey::parseHashfn(SignetApplication::get()->getHashfn(), scrypt, cfg);
		m_authSecurityLevel = addUnlockTime(&m_securityLevelComment, known ? (int)scrypt.log2N - 11 : 0);
		if (known && cfg.required) {
			addSpacing(9);
			addText(QString("Your YubiKey (slot %1) stays switched on. You\u2019ll touch it "
				"twice: once to confirm the current password, once to lock the vault with the new one.")
				.arg(cfg.slot));
		}
	}
	addSpacing(9);
	m_generatingKeys = addText("Making the new keys\u2026");
	m_generatingKeys->hide();

	setPrimary("Change password");
	m_changePasswordBtn = primaryButton();
	setFooterNote("You\u2019ll press the Signet\u2019s button once to confirm.");
	finish(560, 640, 460);

	connect(m_changePasswordBtn, SIGNAL(clicked()), this, SLOT(changePasswordUi()));
	connect(m_newPasswordEdit, SIGNAL(textEdited(QString)), this, SLOT(newPasswordTextEdited(QString)));
	connect(m_newPasswordRepeatEdit, SIGNAL(textEdited(QString)), this, SLOT(newPasswordTextEdited(QString)));
	connect(m_oldPasswordEdit, SIGNAL(textEdited(QString)), this, SLOT(oldPasswordTextEdited(QString)));
	for (QLineEdit *e : {m_oldPasswordEdit, m_newPasswordEdit, m_newPasswordRepeatEdit}) {
		connect(e, SIGNAL(textChanged(QString)), this, SLOT(updateButton()));
	}
	updateButton();
	m_oldPasswordEdit->setFocus();
}

void ChangeMasterPassword::updateButton()
{
	m_changePasswordBtn->setEnabled(!m_busy && !m_oldPasswordEdit->text().isEmpty() &&
					!m_newPasswordEdit->text().isEmpty() &&
					!m_newPasswordRepeatEdit->text().isEmpty());
}

void ChangeMasterPassword::setInputsEnabled(bool enabled)
{
	m_busy = !enabled;
	m_newPasswordEdit->setEnabled(enabled);
	m_newPasswordRepeatEdit->setEnabled(enabled);
	m_oldPasswordEdit->setEnabled(enabled);
	m_authSecurityLevel->setEnabled(enabled);
	updateButton();
}

void ChangeMasterPassword::keysReady(int status)
{
	m_generatingKeys->hide();
	if (status != HwKey::STATUS_OK) {
		setInputsEnabled(true);
		m_securityLevelComment->show();
		if (status != HwKey::STATUS_CANCELED) {
			SignetApplication::messageBoxError(
				(status == HwKey::STATUS_BAD_SETTINGS || status == HwKey::STATUS_WEAK_SETTINGS) ?
				QMessageBox::Critical : QMessageBox::Warning,
				"Change master password", HwKey::statusMessage((HwKey::Status)status), this);
		}
		return;
	}
	QByteArray oldKey = m_rekey->takeOldKey();
	QByteArray newKey = m_rekey->takeNewKey();
	m_newHashfn = m_rekey->newHashfn();
	m_newSalt = m_rekey->newSalt();
	m_buttonDialog = new ButtonWaitDialog("Change master password", "change the master password", this, true);
	connect(m_buttonDialog, SIGNAL(finished(int)), this, SLOT(changePasswordFinished(int)));
	m_buttonDialog->show();
	::signetdev_change_master_password(NULL, &m_signetdevCmdToken,
					   (u8 *)oldKey.data(), oldKey.length(),
					   (u8 *)newKey.data(), newKey.length(),
					   (u8 *)m_newHashfn.data(), m_newHashfn.length(),
					   (u8 *)m_newSalt.data(), m_newSalt.length());
	// The command keeps its own copy.
	HwKey::wipe(oldKey);
	HwKey::wipe(newKey);
}

ChangeMasterPassword::~ChangeMasterPassword()
{
	m_rekey->cancel();
}

void ChangeMasterPassword::newPasswordTextEdited(QString s)
{
	Q_UNUSED(s);
	m_newPasswordWarningMessage->hide();
}

void ChangeMasterPassword::oldPasswordTextEdited(QString s)
{
	Q_UNUSED(s);
	m_oldPasswordWarningMessage->hide();
}

void ChangeMasterPassword::changePasswordUi()
{
	if (m_newPasswordEdit->text() != m_newPasswordRepeatEdit->text()) {
		setError(m_newPasswordWarningMessage, "The new passwords don\u2019t match. Type them again.");
		return;
	}
	if (!checkPasswordStrength(m_newPasswordEdit->text(), m_newPasswordWarningMessage)) {
		m_newPasswordEdit->setFocus();
		return;
	}
	SignetApplication *app = SignetApplication::get();
	HwKey::ScryptParams oldScrypt;
	HwKey::Config cfg;
	if (!HwKey::parseHashfn(app->getHashfn(), oldScrypt, cfg)) {
		SignetApplication::messageBoxError(QMessageBox::Critical, "Change master password",
			HwKey::statusMessage(HwKey::hashfnTooWeak(app->getHashfn()) ?
					     HwKey::STATUS_WEAK_SETTINGS : HwKey::STATUS_BAD_SETTINGS), this);
		return;
	}
	// The old password is turned into a login key with the Signet's
	// settings, so the same check as for an unlock (fix A6).
	if (app->mainWindow() && !app->mainWindow()->confirmUnlockSettings("Change master password", this)) {
		return;
	}

	HwKey::Rekey::Request req;
	req.oldPassword = m_oldPasswordEdit->text();
	req.oldHashfn = app->getHashfn();
	req.oldSalt = app->getSalt();
	req.newPassword = m_newPasswordEdit->text();
	req.newScrypt.log2N = 11 + m_authSecurityLevel->currentData().toInt();
	req.newScrypt.r = 8;
	req.newScrypt.p = 1;
	// Keep the YubiKey exactly as it is: same slot, same padding, so the
	// recovery secret or backup key keeps working.
	req.newRequired = cfg.required;
	req.newSlot = cfg.slot;
	req.knownPadMode = cfg.padMode;
	req.proof = HwKey::Rekey::PROOF_NONE;
	req.keyLength = app->getKeyLength();

	setInputsEnabled(false);
	m_generatingKeys->show();
	m_securityLevelComment->hide();
	m_rekey->start(req);
	HwKey::wipe(req.oldPassword);
	HwKey::wipe(req.newPassword);
}

void ChangeMasterPassword::changePasswordFinished(int code)
{
	if (code != QMessageBox::Ok) {
		m_securityLevelComment->show();
		::signetdev_cancel_button_wait();
		setInputsEnabled(true);
	}
}

void ChangeMasterPassword::signetdevCmdResp(signetdevCmdRespInfo info)
{
	int code = info.resp_code;

	if (m_signetdevCmdToken != info.token) {
		return;
	}
	m_signetdevCmdToken = -1;
	if (m_buttonDialog) {
		m_buttonDialog->done(QMessageBox::Ok);
		m_buttonDialog->deleteLater();
		m_buttonDialog = nullptr;
	}

	switch (code) {
	case OKAY: {
		SignetApplication::get()->setKeySettings(m_newHashfn, m_newSalt);
		emit saltChanged();
		emit passwordChanged();
		accept();
	}
	break;
	case BAD_PASSWORD:
		setError(m_oldPasswordWarningMessage, "That\u2019s not the current password (or not the right YubiKey). Try again.");
		setInputsEnabled(true);
		m_oldPasswordEdit->setFocus();
		m_oldPasswordEdit->selectAll();
		m_securityLevelComment->show();
		break;
	case BUTTON_PRESS_TIMEOUT:
	case BUTTON_PRESS_CANCELED:
		setInputsEnabled(true);
		m_securityLevelComment->show();
		break;
	case SIGNET_ERROR_DISCONNECT:
	case SIGNET_ERROR_QUIT:
		close();
		break;
	default: {
		emit abort();
		close();
	}
	break;
	}
}

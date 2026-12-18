#include "hardwarekeydialog.h"

extern "C" {
#include "signetdev/host/signetdev.h"
};

#include <QBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>

#include "buttonwaitdialog.h"
#include "entryform.h"
#include "pagewidgets.h"
#include "theme.h"
#include "mainwindow.h"
#include "touchprompt.h"
#include "hwkey/loginkey.h"
#include "hwkey/rekey.h"

namespace {
const char TITLE[] = "YubiKey";

enum { DO_REFRESH, DO_REPLACE, DO_DISABLE };
}

HardwareKeyDialog::HardwareKeyDialog(QWidget *parent) :
	PanelDialog(TITLE, "lock", QString(), parent),
	m_enabledNow(false),
	m_slotNow(0),
	m_padModeNow(HwKey::PAD_UNKNOWN),
	m_buttonDialog(nullptr),
	m_signetdevCmdToken(-1),
	m_pendingAction(ACTION_ENABLE)
{
	setWindowModality(Qt::WindowModal);

	HwKey::ScryptParams scrypt;
	HwKey::Config cfg;
	HwKey::parseHashfn(SignetApplication::get()->getHashfn(), scrypt, cfg);
	m_enabledNow = cfg.required;
	m_slotNow = cfg.slot;
	m_padModeNow = cfg.padMode;

	m_rekey = new HwKey::Rekey(this);
	connect(m_rekey, SIGNAL(finished(int)), this, SLOT(keysReady(int)));
	connect(m_rekey, SIGNAL(backupKeyNeeded()), this, SLOT(backupKeyNeeded()));
	HwKey::Rekey *rekey = m_rekey;
	TouchPrompt::attach(m_rekey->builder(), this, TITLE,
			    [rekey]() { return rekey->stepDescription(); });
	connect(SignetApplication::get(), SIGNAL(signetdevCmdResp(signetdevCmdRespInfo)),
		this, SLOT(signetdevCmdResp(signetdevCmdRespInfo)));

	setSubtitle(m_enabledNow ?
		QString("On for this Signet (slot %1). Unlocking needs your master password and a touch "
			"of the key.").arg(m_slotNow) :
		QString("Off. Unlocking needs only your master password."));

	addText("With a YubiKey switched on, your Signet only unlocks with your master password "
		"and a touch of your YubiKey. Everything happens on this computer, with no internet. "
		"It works with the YubiKey 5 series and the YubiKey NEO (not the blue Security Key or "
		"the YubiKey Bio).");
	addSpacing(12);
	m_password = addInput("Master password", true);
	m_passwordError = addError();

	// Proving the current YubiKey, when one is on.
	m_currentBox = beginSection("Your current YubiKey");
	addText("You\u2019ll be asked to touch it.");
	m_useRecovery = addToggle("I don\u2019t have it: use its recovery secret instead");
	m_currentRecoveryBox = new QWidget();
	{
		QVBoxLayout *l = new QVBoxLayout(m_currentRecoveryBox);
		l->setContentsMargins(0, 0, 0, 0);
		l->setSpacing(Theme::px(7));
		m_currentRecovery = EntryForm::makeInput("Recovery secret");
		m_currentRecovery->setEchoMode(QLineEdit::Password);
		m_currentRecovery->setPlaceholderText("40 characters, 0-9 and a-f");
		EntryForm::addShowToggle(m_currentRecovery, "recovery secret");
		l->addWidget(EntryForm::fieldLabel("Recovery secret", m_currentRecovery));
		l->addWidget(m_currentRecovery);
	}
	m_currentBox->layout()->addWidget(m_currentRecoveryBox);
	endSection();

	m_actionBox = beginSection("What to do");
	m_action = new PageUi::Segmented(QStringList() << "Refresh the challenge" << "Switch key or slot" << "Turn off",
				 "What to do");
	// Refreshing is what this window is used for most, so it comes first.
	m_action->setCurrent(DO_REFRESH);
	m_actionBox->layout()->addWidget(m_action);
	m_actionNote = addText(QString());
	m_refreshCheckRow = new QWidget();
	{
		QVBoxLayout *l = new QVBoxLayout(m_refreshCheckRow);
		l->setContentsMargins(0, 0, 0, 0);
		QHBoxLayout *row = new QHBoxLayout();
		row->setSpacing(Theme::px(10));
		m_refreshCheckBackup = new PageUi::ToggleSwitch("Also check a backup YubiKey");
		row->addWidget(m_refreshCheckBackup, 0, Qt::AlignTop);
		row->addWidget(PageUi::makeLabel("Also check that a backup YubiKey still matches", 13, 400,
						 Theme::colors().buttonText), 1);
		l->addLayout(row);
	}
	m_actionBox->layout()->addWidget(m_refreshCheckRow);
	endSection();

	// Setting up a (new) YubiKey.
	m_newBox = beginSection(m_enabledNow ? "The YubiKey to use from now on" : "Set up your YubiKey");
	addText("First, set up a challenge-response slot with Yubico\u2019s free YubiKey Manager: "
		"Applications, OTP, pick a slot, Configure, Challenge-response. Click Generate, write down "
		"the secret key it shows, and tick Require touch. (On the command line: ykman otp chalresp "
		"--touch --generate 2.) A slot already used for KeePassXC works too.");
	addSpacing(6);
	m_slot = new EntryForm::ChoiceBox("YubiKey slot");
	m_slot->addChoice("Slot 2 (long touch)", "2");
	m_slot->addChoice("Slot 1 (short touch)", "1");
	QLabel *slotLabel = addLabel("Slot");
	slotLabel->setBuddy(m_slot);
	m_newBox->layout()->addWidget(m_slot);
	addSpacing(9);
	m_proof = new EntryForm::ChoiceBox("If the YubiKey is lost");
	m_proof->addChoice("I wrote down the slot\u2019s secret", "secret");
	m_proof->addChoice("I have a backup YubiKey with the same secret", "backup");
	QLabel *proofLabel = addLabel("If this YubiKey is lost or breaks");
	proofLabel->setBuddy(m_proof);
	m_newBox->layout()->addWidget(m_proof);
	addText("You\u2019ll need the slot\u2019s secret or a backup YubiKey to get into your vault. "
		"Show the app you have one before it switches on.");
	m_proofSecretBox = new QWidget();
	{
		QVBoxLayout *l = new QVBoxLayout(m_proofSecretBox);
		l->setContentsMargins(0, Theme::px(4), 0, 0);
		l->setSpacing(Theme::px(7));
		m_proofSecretEdit = EntryForm::makeInput("The slot's secret");
		m_proofSecretEdit->setEchoMode(QLineEdit::Password);
		m_proofSecretEdit->setPlaceholderText("40 characters, 0-9 and a-f");
		EntryForm::addShowToggle(m_proofSecretEdit, "secret");
		l->addWidget(EntryForm::fieldLabel("The slot\u2019s secret", m_proofSecretEdit));
		l->addWidget(m_proofSecretEdit);
	}
	m_newBox->layout()->addWidget(m_proofSecretBox);
	endSection();

	addSpacing(12);
	m_working = addText("Working\u2026");
	m_working->hide();

	setPrimary(m_enabledNow ? "Apply" : "Turn on");
	m_applyButton = primaryButton();
	cancelButton()->setText("Close");
	setFooterNote("You\u2019ll press the Signet\u2019s button once to confirm.");
	finish(620, 760, 460);
	styleRecoveryInputs();

	connect(m_applyButton, SIGNAL(clicked()), this, SLOT(apply()));
	connect(m_useRecovery, SIGNAL(toggled(bool)), this, SLOT(updateVisibility()));
	connect(m_action, SIGNAL(currentChanged(int)), this, SLOT(updateVisibility()));
	connect(m_proof, SIGNAL(choiceChanged()), this, SLOT(updateVisibility()));
	connect(m_password, &QLineEdit::textEdited, this, [this]() { setError(m_passwordError, QString()); });
	connect(Theme::Notifier::get(), &Theme::Notifier::changed, this, [this]() { styleRecoveryInputs(); });
	updateVisibility();
	m_password->setFocus();
}

void HardwareKeyDialog::styleRecoveryInputs()
{
	EntryForm::styleInput(m_currentRecovery);
	EntryForm::styleInput(m_proofSecretEdit);
}

HardwareKeyDialog::~HardwareKeyDialog()
{
	m_rekey->cancel();
}

HardwareKeyDialog::Action HardwareKeyDialog::currentAction() const
{
	if (!m_enabledNow) {
		return ACTION_ENABLE;
	}
	switch (m_action->current()) {
	case DO_REFRESH:
		return ACTION_REFRESH;
	case DO_DISABLE:
		return ACTION_DISABLE;
	default:
		return ACTION_REPLACE;
	}
}

void HardwareKeyDialog::updateVisibility()
{
	m_currentBox->setVisible(m_enabledNow);
	m_currentRecoveryBox->setVisible(m_useRecovery->isChecked());
	m_actionBox->setVisible(m_enabledNow);
	Action action = currentAction();
	m_newBox->setVisible(action == ACTION_ENABLE || action == ACTION_REPLACE);
	m_refreshCheckRow->setVisible(action == ACTION_REFRESH);
	m_proofSecretBox->setVisible(m_proof->currentData() == "secret");
	m_actionNote->setText(action == ACTION_REFRESH ?
		QString("Gives your Signet a new random challenge, so an answer your YubiKey gave before can "
			"no longer unlock it. Your password, your YubiKeys and the recovery secret keep working.") :
		action == ACTION_DISABLE ?
		QString("After this, anyone with your master password and your Signet can unlock it, "
			"without the YubiKey.") :
		QString("Moves the Signet to another YubiKey, or another slot on this one."));
	if (m_enabledNow) {
		m_applyButton->setText(action == ACTION_DISABLE ? "Turn off" :
				       action == ACTION_REFRESH ? "Refresh" : "Switch key");
		m_applyButton->setKind(action == ACTION_DISABLE ? ThemeButton::DangerPrimary : ThemeButton::Primary);
	}
}

void HardwareKeyDialog::setBusy(bool busy)
{
	m_working->setVisible(busy);
	m_applyButton->setEnabled(!busy);
	m_password->setEnabled(!busy);
	m_action->setEnabled(!busy);
	m_currentBox->setEnabled(!busy);
	m_actionBox->setEnabled(!busy);
	m_newBox->setEnabled(!busy);
}

void HardwareKeyDialog::showError(int status)
{
	if (status == HwKey::STATUS_CANCELED) {
		return;
	}
	Action action = currentAction();
	int slot = (action == ACTION_DISABLE || action == ACTION_REFRESH) ? m_slotNow :
		m_slot->currentData().toInt();
	SignetApplication::messageBoxError(
		(status == HwKey::STATUS_BAD_SETTINGS || status == HwKey::STATUS_WEAK_SETTINGS) ?
		QMessageBox::Critical : QMessageBox::Warning,
		TITLE, HwKey::statusMessage((HwKey::Status)status, slot), this);
}

void HardwareKeyDialog::apply()
{
	SignetApplication *app = SignetApplication::get();
	Action action = currentAction();

	HwKey::ScryptParams scrypt;
	HwKey::Config cfg;
	QByteArray hashfn = app->getHashfn();
	if (!HwKey::parseHashfn(hashfn, scrypt, cfg)) {
		showError(HwKey::hashfnTooWeak(hashfn) ? HwKey::STATUS_WEAK_SETTINGS : HwKey::STATUS_BAD_SETTINGS);
		return;
	}

	if (m_password->text().isEmpty()) {
		setError(m_passwordError, "Type your master password first.");
		m_password->setFocus();
		return;
	}
	// The password is turned into a login key with the Signet's settings,
	// so the same check as for an unlock (fix A6).
	if (app->mainWindow() && !app->mainWindow()->confirmUnlockSettings(TITLE, this)) {
		return;
	}

	HwKey::Rekey::Request req;
	req.oldPassword = m_password->text();
	req.newPassword = m_password->text();
	req.oldHashfn = hashfn;
	req.oldSalt = app->getSalt();
	req.newScrypt = scrypt;
	req.keyLength = app->getKeyLength();

	if (m_enabledNow && m_useRecovery->isChecked()) {
		QString text = m_currentRecovery->text();
		bool ok = HwKey::parseSecret(text, req.oldRecoverySecret);
		HwKey::wipe(text);
		if (!ok) {
			showError(HwKey::STATUS_BAD_SECRET);
			return;
		}
	}

	if (action == ACTION_DISABLE) {
		QMessageBox::StandardButton b = QMessageBox::warning(this, TITLE,
			"Turn the YubiKey off?\n\nAfter this, anyone with your master password and your Signet "
			"can unlock it, without the YubiKey.",
			QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel);
		if (b != QMessageBox::Yes) {
			HwKey::wipe(req.oldPassword);
			HwKey::wipe(req.newPassword);
			HwKey::wipe(req.oldRecoverySecret);
			return;
		}
		req.newRequired = false;
	} else if (action == ACTION_REFRESH) {
		// Same password, key and slot; only a new salt (and challenge).
		req.newRequired = true;
		req.newSlot = m_slotNow;
		req.knownPadMode = m_padModeNow;
		req.refresh = true;
		req.proof = m_refreshCheckBackup->isChecked() ? HwKey::Rekey::PROOF_BACKUP_KEY :
			HwKey::Rekey::PROOF_NONE;
	} else {
		req.newRequired = true;
		req.newSlot = m_slot->currentData().toInt();
		req.knownPadMode = HwKey::PAD_UNKNOWN; // learn it from the key
		if (m_proof->currentData() == "secret") {
			QString text = m_proofSecretEdit->text();
			bool ok = HwKey::parseSecret(text, req.proofSecret);
			HwKey::wipe(text);
			if (!ok) {
				HwKey::wipe(req.oldRecoverySecret);
				showError(HwKey::STATUS_BAD_SECRET);
				return;
			}
			req.proof = HwKey::Rekey::PROOF_SECRET;
		} else {
			req.proof = HwKey::Rekey::PROOF_BACKUP_KEY;
		}
	}

	m_pendingAction = action;
	setBusy(true);
	m_rekey->start(req);
	HwKey::wipe(req.oldPassword);
	HwKey::wipe(req.newPassword);
	HwKey::wipe(req.oldRecoverySecret);
	HwKey::wipe(req.proofSecret);
}

void HardwareKeyDialog::backupKeyNeeded()
{
	QMessageBox::StandardButton b = QMessageBox::information(this, TITLE,
		"Your main YubiKey worked.\n\nNow unplug it, plug in your backup YubiKey, and press OK. "
		"You'll be asked to touch the backup key.",
		QMessageBox::Ok | QMessageBox::Cancel, QMessageBox::Ok);
	if (b == QMessageBox::Ok) {
		m_rekey->continueWithBackupKey();
	} else {
		m_rekey->cancel();
	}
}

void HardwareKeyDialog::keysReady(int status)
{
	if (status != HwKey::STATUS_OK) {
		setBusy(false);
		showError(status);
		return;
	}
	QByteArray oldKey = m_rekey->takeOldKey();
	QByteArray newKey = m_rekey->takeNewKey();
	m_newHashfn = m_rekey->newHashfn();
	m_newSalt = m_rekey->newSalt();
	m_buttonDialog = new ButtonWaitDialog(TITLE,
		m_pendingAction == ACTION_DISABLE ? "turn the YubiKey off" :
		m_pendingAction == ACTION_REFRESH ? "refresh the YubiKey challenge" : "switch the YubiKey on",
		this, true);
	connect(m_buttonDialog, SIGNAL(finished(int)), this, SLOT(buttonDialogFinished(int)));
	m_buttonDialog->show();
	::signetdev_change_master_password(NULL, &m_signetdevCmdToken,
					   (u8 *)oldKey.data(), oldKey.length(),
					   (u8 *)newKey.data(), newKey.length(),
					   (u8 *)m_newHashfn.data(), m_newHashfn.length(),
					   (u8 *)m_newSalt.data(), m_newSalt.length());
	HwKey::wipe(oldKey);
	HwKey::wipe(newKey);
}

void HardwareKeyDialog::buttonDialogFinished(int code)
{
	if (code != QMessageBox::Ok) {
		::signetdev_cancel_button_wait();
		setBusy(false);
	}
}

void HardwareKeyDialog::signetdevCmdResp(signetdevCmdRespInfo info)
{
	if (m_signetdevCmdToken != info.token) {
		return;
	}
	m_signetdevCmdToken = -1;
	if (m_buttonDialog) {
		m_buttonDialog->done(QMessageBox::Ok);
		m_buttonDialog->deleteLater();
		m_buttonDialog = nullptr;
	}
	setBusy(false);

	switch (info.resp_code) {
	case OKAY: {
		SignetApplication::get()->setKeySettings(m_newHashfn, m_newSalt);
		emit saltChanged();
		QString msg = m_pendingAction == ACTION_DISABLE ?
			QString("The YubiKey is now off. Your Signet unlocks with the master password alone.") :
			m_pendingAction == ACTION_REFRESH ?
			QString("Done. Your Signet now asks your YubiKey a new challenge. Your password and "
				"YubiKeys are unchanged.\n\nBackup files and backup Signets made before now still "
				"use the old challenge until you make a new backup (or refresh them too).") :
			QString("Done. From now on your Signet needs your master password and a touch of your "
				"YubiKey to unlock.\n\nImportant: make a new backup now (Device and backups, Back up now). "
				"Backups made before today can still be opened with the password alone, so store "
				"or delete them with that in mind.\n\nKeep the slot's secret or your backup "
				"YubiKey somewhere safe and separate from your Signet.");
		MainWindow *mw = SignetApplication::get()->mainWindow();
		if (m_pendingAction != ACTION_REFRESH && mw &&
		    mw->getSettings()->backupSeal.mode == BackupSeal::MODE_YUBIKEY) {
			msg += "\n\nNew backups are still sealed with the YubiKey set up before. To seal them "
			       "differently, set sealing up again under Device and backups, Seal backups.";
		}
		QMessageBox *box = SignetApplication::messageBoxError(QMessageBox::Information, TITLE, msg, this);
		connect(box, SIGNAL(finished(int)), this, SLOT(close()));
	} break;
	case BAD_PASSWORD:
		SignetApplication::messageBoxError(QMessageBox::Warning, TITLE,
			"Incorrect master password, or not the right YubiKey or recovery secret. Nothing was changed.", this);
		break;
	case BUTTON_PRESS_TIMEOUT:
	case BUTTON_PRESS_CANCELED:
		SignetApplication::messageBoxError(QMessageBox::Information, TITLE,
			"The Signet\u2019s button wasn\u2019t pressed, so nothing was changed.", this);
		break;
	case SIGNET_ERROR_DISCONNECT:
	case SIGNET_ERROR_QUIT:
		close();
		break;
	default:
		emit abort();
		close();
		break;
	}
}

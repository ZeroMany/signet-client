#include "sealbackups.h"

#include <QBoxLayout>
#include <QFontDatabase>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>

#include "entryform.h"
#include "localsettings.h"
#include "mainwindow.h"
#include "pagewidgets.h"
#include "signetapplication.h"
#include "theme.h"
#include "touchprompt.h"
#include "hwkey/loginkey.h"
#include "hwkey/loginkeybuilder.h"

namespace {
const char TITLE[] = "Seal backups";

// The Signet's YubiKey setting now: slot and padding, or false if it has none.
bool signetYubiKey(int *slot, int *padMode)
{
	HwKey::ScryptParams scrypt;
	HwKey::Config cfg;
	if (!HwKey::parseHashfn(SignetApplication::get()->getHashfn(), scrypt, cfg) || !cfg.required) {
		return false;
	}
	*slot = cfg.slot;
	*padMode = cfg.padMode;
	return cfg.slot > 0 && cfg.padMode != HwKey::PAD_UNKNOWN;
}

QLabel *codeLabel(const QString &text)
{
	QLabel *l = new QLabel(text);
	QFont f = QFontDatabase::systemFont(QFontDatabase::FixedFont);
	f.setPixelSize(Theme::px(19));
	f.setWeight(QFont::DemiBold);
	l->setFont(f);
	l->setWordWrap(true);
	l->setTextInteractionFlags(Qt::TextSelectableByMouse);
	// In the style sheet too: the dialog's own style sheet sets label fonts.
	l->setStyleSheet(QString("font-family: \"%1\"; font-size: %2px; font-weight: 600; color: %3; "
				 "background: %4; border-radius: %5px; padding: %6px;")
			 .arg(f.family()).arg(Theme::px(19))
			 .arg(Theme::colors().text.name(), Theme::colors().hover.name())
			 .arg(Theme::px(10)).arg(Theme::px(14)));
	return l;
}
}

//
// Seal backups
//

SealBackupsDialog::SealBackupsDialog(MainWindow *mainWindow) :
	PanelDialog(TITLE, "lock", QString(), mainWindow),
	m_mainWindow(mainWindow),
	m_yubiKeyOffered(false),
	m_slot(0),
	m_padMode(0)
{
	setWindowModality(Qt::WindowModal);
	const BackupSeal::Padlock &now = mainWindow->getSettings()->backupSeal;
	setSubtitle(stateText(now, !mainWindow->getSettings()->backupSealDamaged.isEmpty()));
	m_yubiKeyOffered = signetYubiKey(&m_slot, &m_padMode) || now.mode == BackupSeal::MODE_YUBIKEY;

	m_builder = new HwKey::LoginKeyBuilder(this);
	connect(m_builder, SIGNAL(finished(int)), this, SLOT(touched(int)));
	TouchPrompt::attach(m_builder, this, TITLE, QString("This sets up sealing. Making backups won\u2019t need the YubiKey."));

	addText("Sealing locks every new backup file a second time, so a copy of it is no use without your "
		"YubiKey or a backup code you wrote down, even to someone who knows your master password. "
		"Backing up works as before. Only restoring needs the YubiKey or the code, for example when "
		"you update your spare Signet.");
	addSpacing(6);
	addText("The app keeps only a \u201cpadlock\u201d in its settings: it can lock backups but never open "
		"them. Changing this affects only new backups. Older sealed backups still need what sealed "
		"them, and unsealed ones open as before.");
	addSpacing(6);
	addText("The seal uses two locks at once, X25519 and ML-KEM-1024. ML-KEM-1024 is NIST’s standard "
		"for keeping data safe from future quantum computers, so a backup copied today stays sealed "
		"even if one of the two is broken later.");
	addSpacing(12);

	QWidget *modeBox = beginSection("Seal new backups with");
	QStringList labels;
	labels << "Off";
	if (m_yubiKeyOffered) {
		labels << "YubiKey";
	}
	labels << "Backup code";
	m_mode = new PageUi::Segmented(labels, "Seal new backups with");
	modeBox->layout()->addWidget(m_mode);
	m_note = addText(QString());
	endSection();

	m_codeBox = beginSection(QString());
	m_codeChoice = new EntryForm::ChoiceBox("Backup code");
	m_codeChoice->addChoice("Make a new backup code", "new");
	m_codeChoice->addChoice("Use a backup code I already have", "existing");
	m_codeBox->layout()->addWidget(m_codeChoice);
	m_existingBox = new QWidget();
	{
		QVBoxLayout *l = new QVBoxLayout(m_existingBox);
		l->setContentsMargins(0, Theme::px(8), 0, 0);
		l->setSpacing(Theme::px(7));
		m_existing = EntryForm::makeInput("Backup code");
		m_existing->setPlaceholderText("11 groups of 5 letters and digits");
		l->addWidget(EntryForm::fieldLabel("Your backup code", m_existing));
		l->addWidget(m_existing);
	}
	m_codeBox->layout()->addWidget(m_existingBox);
	endSection();
	m_error = addError();

	// Set up before ML-KEM: the same code can be typed in to add it.
	if (now.mode == BackupSeal::MODE_CODE && !BackupSeal::postQuantum(now.publicKey)) {
		m_codeChoice->setCurrentData("existing");
	}
	switch (now.mode) {
	case BackupSeal::MODE_YUBIKEY:
		m_mode->setCurrent(1);
		break;
	case BackupSeal::MODE_CODE:
		m_mode->setCurrent(labels.size() - 1);
		break;
	default:
		m_mode->setCurrent(0);
	}

	setPrimary("Turn on");
	cancelButton()->setText("Close");
	finish(600, 700, 420);
	EntryForm::styleInput(m_existing);
	connect(Theme::Notifier::get(), &Theme::Notifier::changed, this, [this]() { EntryForm::styleInput(m_existing); });
	connect(primaryButton(), SIGNAL(clicked()), this, SLOT(apply()));
	connect(m_mode, SIGNAL(currentChanged(int)), this, SLOT(updateVisibility()));
	connect(m_codeChoice, SIGNAL(choiceChanged()), this, SLOT(updateVisibility()));
	connect(m_existing, &QLineEdit::textEdited, this, [this]() { setError(m_error, QString()); });
	updateVisibility();
}

SealBackupsDialog::~SealBackupsDialog()
{
	m_builder->cancel();
}

QString SealBackupsDialog::stateText(const BackupSeal::Padlock &padlock, bool damaged, bool *warn)
{
	if (warn) {
		*warn = false;
	}
	if (damaged && padlock.mode == BackupSeal::MODE_OFF) {
		if (warn) {
			*warn = true;
		}
		return "The setting in config.json can\u2019t be read, so new backups can\u2019t be sealed. Set "
		       "sealing up again.";
	}
	QString print = BackupSeal::fingerprintText(BackupSeal::fingerprint(padlock.publicKey));
	switch (padlock.mode) {
	case BackupSeal::MODE_YUBIKEY: {
		int slot = 0, padMode = 0;
		if (!signetYubiKey(&slot, &padMode) || slot != padlock.slot || padMode != padlock.padMode) {
			if (warn) {
				*warn = true;
			}
			return QString("On, with the YubiKey set up before (slot %1). This Signet\u2019s YubiKey setting "
				       "has changed since, so set sealing up again.").arg(padlock.slot);
		}
		if (!BackupSeal::postQuantum(padlock.publicKey)) {
			if (warn) {
				*warn = true;
			}
			return QString("On, with your YubiKey (slot %1), but set up before the protection against "
				       "quantum computers. Set sealing up again to add it to new backups.").arg(padlock.slot);
		}
		return QString("On, with your YubiKey (slot %1). Padlock %2.").arg(padlock.slot).arg(print);
	}
	case BackupSeal::MODE_CODE:
		if (!BackupSeal::postQuantum(padlock.publicKey)) {
			if (warn) {
				*warn = true;
			}
			return "On, with a backup code, but set up before the protection against quantum computers. "
			       "Set sealing up again, with the same code if you like, to add it to new backups.";
		}
		return QString("On, with a backup code. Padlock %1.").arg(print);
	default:
		return "Off. Backups are protected by your master password, and your YubiKey if it\u2019s on.";
	}
}

BackupSeal::Mode SealBackupsDialog::selectedMode() const
{
	int i = m_mode->current();
	if (i == 0) {
		return BackupSeal::MODE_OFF;
	}
	if (m_yubiKeyOffered && i == 1) {
		return BackupSeal::MODE_YUBIKEY;
	}
	return BackupSeal::MODE_CODE;
}

void SealBackupsDialog::updateVisibility()
{
	BackupSeal::Mode now = m_mainWindow->getSettings()->backupSeal.mode;
	BackupSeal::Mode mode = selectedMode();
	int slot = 0, padMode = 0;
	bool yubiKeyReady = signetYubiKey(&slot, &padMode);
	setError(m_error, QString());
	m_codeBox->setVisible(mode == BackupSeal::MODE_CODE);
	m_existingBox->setVisible(m_codeChoice->currentData() == "existing");
	switch (mode) {
	case BackupSeal::MODE_OFF:
		m_note->setText("New backups are protected as before: by your master password, and your YubiKey "
				"if it\u2019s on. Anyone with a copy of a backup can try to guess the password.");
		// A setting that can't be read is cleared with Turn off too.
		setPrimary(now == BackupSeal::MODE_OFF && m_mainWindow->getSettings()->backupSealDamaged.isEmpty() ?
			   QString() : QString("Turn off"));
		break;
	case BackupSeal::MODE_YUBIKEY:
		m_note->setText(yubiKeyReady ?
			QString("Turning this on takes one touch of your YubiKey (slot %1). Making a backup needs "
				"nothing more; restoring one takes one touch. The YubiKey\u2019s recovery secret opens "
				"these backups too, so keep it as safe as the YubiKey. If both the YubiKey and its "
				"recovery secret are lost, backups sealed this way can\u2019t be restored by "
				"anyone.").arg(slot) :
			QString("This Signet doesn\u2019t unlock with a YubiKey now. Set one up under How you "
				"unlock first, or choose Backup code."));
		setPrimary(yubiKeyReady ? (now == BackupSeal::MODE_YUBIKEY ? QString("Set up again") : QString("Turn on")) :
			   QString());
		break;
	case BackupSeal::MODE_CODE:
		m_note->setText("Signet Vibe shows a backup code once, for you to write down and keep away from this "
				"computer. Making a backup needs nothing more; restoring one asks for the code. The "
				"app doesn\u2019t keep it: if the code is lost, backups sealed with it can\u2019t be "
				"restored by anyone. Keep it as long as you keep any of those backups.");
		setPrimary(now != BackupSeal::MODE_CODE ? QString("Turn on") :
			   !BackupSeal::postQuantum(m_mainWindow->getSettings()->backupSeal.publicKey) ||
			   m_codeChoice->currentData() == "existing" ? QString("Set up again") :
			   QString("Change the code"));
		break;
	}
}

void SealBackupsDialog::apply()
{
	switch (selectedMode()) {
	case BackupSeal::MODE_OFF: {
		QMessageBox box(QMessageBox::Question, TITLE, "Stop sealing new backups?",
				QMessageBox::Yes | QMessageBox::Cancel, this);
		box.setInformativeText("Backups you make from now on can be restored with your master password "
				       "(and YubiKey, if it\u2019s on) alone. Backups already sealed still need what "
				       "sealed them, so keep that.");
		box.button(QMessageBox::Yes)->setText("Turn off");
		box.setDefaultButton(QMessageBox::Cancel);
		if (box.exec() == QMessageBox::Yes) {
			save(BackupSeal::Padlock(), QString());
		}
		break;
	}
	case BackupSeal::MODE_YUBIKEY:
		if (!signetYubiKey(&m_slot, &m_padMode)) {
			updateVisibility();
			return;
		}
		// A new random salt picks a new backup-only challenge; backups
		// sealed before keep the one in their own header.
		m_sealSalt = BackupSeal::newSealSalt();
		primaryButton()->setEnabled(false);
		m_builder->startTouch(m_slot, BackupSeal::challenge(m_sealSalt));
		break;
	case BackupSeal::MODE_CODE: {
		QByteArray key;
		if (m_codeChoice->currentData() == "existing") {
			QString text = m_existing->text();
			bool ok = BackupSeal::parseCode(text, &key);
			HwKey::wipe(text);
			if (!ok) {
				setError(m_error, "That isn\u2019t a backup code, or a letter is wrong. It has 11 groups of 5 "
					 "letters and digits.");
				m_existing->setFocus();
				return;
			}
		} else {
			key = BackupSeal::newCodeKey();
			if (!showNewCode(key)) {
				BackupSeal::wipe(key);
				return;
			}
		}
		BackupSeal::Padlock p;
		p.mode = BackupSeal::MODE_CODE;
		p.publicKey = BackupSeal::padlockFor(key);
		BackupSeal::wipe(key);
		m_existing->clear();
		if (p.publicKey.isEmpty()) {
			setError(m_error, "Signet Vibe couldn’t set up sealing. Try again.");
			return;
		}
		const BackupSeal::Padlock &before = m_mainWindow->getSettings()->backupSeal;
		// The same code as before, set up before ML-KEM: its X25519 lock
		// is the same, but the padlock (and so its fingerprint) is new.
		bool newPadlock = before.mode == BackupSeal::MODE_CODE && !BackupSeal::postQuantum(before.publicKey) &&
				  before.publicKey == p.publicKey.left(BackupSeal::KEY_SIZE);
		save(p, newPadlock ?
		     QString("Backups you make from now on need your backup code to restore. The code is the same, but "
			     "its padlock is new, so write the new one next to it.") :
		     QString("Backups you make from now on need your backup code to restore."));
		break;
	}
	}
}

void SealBackupsDialog::touched(int status)
{
	primaryButton()->setEnabled(true);
	QByteArray response = m_builder->takeResponse();
	if (status != HwKey::STATUS_OK) {
		HwKey::wipe(response);
		if (status != HwKey::STATUS_CANCELED) {
			setError(m_error, HwKey::statusMessage((HwKey::Status)status, m_slot));
		}
		return;
	}
	QByteArray key = BackupSeal::keyFromResponse(response, m_sealSalt);
	HwKey::wipe(response);
	BackupSeal::Padlock p;
	p.mode = BackupSeal::MODE_YUBIKEY;
	p.publicKey = BackupSeal::padlockFor(key);
	BackupSeal::wipe(key);
	p.sealSalt = m_sealSalt;
	p.slot = m_slot;
	p.padMode = m_padMode;
	if (p.publicKey.isEmpty()) {
		setError(m_error, HwKey::statusMessage(HwKey::STATUS_ERROR, m_slot));
		return;
	}
	save(p, QString("Backups you make from now on need a touch of your YubiKey (slot %1), or its recovery "
			"secret, to restore.").arg(m_slot));
}

void SealBackupsDialog::save(const BackupSeal::Padlock &padlock, const QString &done)
{
	m_mainWindow->getSettings()->backupSeal = padlock;
	m_mainWindow->getSettings()->backupSealDamaged = QJsonObject();
	m_mainWindow->saveSettings();
	emit changed();
	if (padlock.mode == BackupSeal::MODE_OFF) {
		accept();
		return;
	}
	QMessageBox box(QMessageBox::Information, TITLE, "Sealing is on", QMessageBox::Ok, this);
	box.setInformativeText(done + " Padlock " +
			       BackupSeal::fingerprintText(BackupSeal::fingerprint(padlock.publicKey)) +
			       " (shown under Device and backups). Make a new backup now, and delete unsealed "
			       "ones you no longer need.");
	box.exec();
	accept();
}

bool SealBackupsDialog::showNewCode(const QByteArray &key)
{
	PanelDialog d("Your backup code", "lock", "Shown only this once", this);
	d.setWindowModality(Qt::WindowModal);
	d.addText("Write it down now, on paper, and keep it somewhere safe, away from this computer. You\u2019ll "
		  "type it to restore a backup made from now on. Without it, those backups can\u2019t be restored "
		  "by anyone.");
	d.addSpacing(10);
	// Four groups to a line.
	QStringList groups = BackupSeal::codeText(key).split('-');
	QStringList lines;
	for (int i = 0; i < groups.size(); i += 4) {
		lines << groups.mid(i, 4).join("  ");
	}
	d.body()->addWidget(codeLabel(lines.join("\n")));
	d.addSpacing(10);
	d.addText("Write this with it, to check later that a code is the right one: padlock " +
		  BackupSeal::fingerprintText(BackupSeal::fingerprint(BackupSeal::padlockFor(key))) + ". Letters "
		  "and digits only; O and 0, and I, L and 1, count as the same.");
	d.addSpacing(10);
	PageUi::ToggleSwitch *wrote = d.addToggle("I wrote it down and keep it away from this computer");
	d.setPrimary("Done");
	d.cancelButton()->setText("Cancel");
	d.finish(560, 560, 420);
	d.primaryButton()->setEnabled(false);
	connect(wrote, &QAbstractButton::toggled, d.primaryButton(), &QWidget::setEnabled);
	connect(d.primaryButton(), SIGNAL(clicked()), &d, SLOT(accept()));
	return d.exec() == QDialog::Accepted;
}

//
// Restoring a sealed backup
//

OpenSealedBackupDialog::OpenSealedBackupDialog(const QByteArray &file, QWidget *parent) :
	PanelDialog("Restore from a backup", "lock", QString(), parent),
	m_file(file),
	m_useRecovery(nullptr),
	m_recoveryBox(nullptr),
	m_recovery(nullptr),
	m_code(nullptr)
{
	setWindowModality(Qt::WindowModal);
	BackupSeal::readHeader(m_file, &m_header);
	setSubtitle("This backup is " + sealedWith(m_header) + ".");
	m_builder = new HwKey::LoginKeyBuilder(this);
	connect(m_builder, SIGNAL(finished(int)), this, SLOT(touched(int)));
	TouchPrompt::attach(m_builder, this, "Restore from a backup", QString("This opens the sealed backup."));

	if (m_header.mode == BackupSeal::MODE_YUBIKEY) {
		addText(QString("Touch your YubiKey (slot %1) to open it: the one that was set up when the backup "
				"was made. If you don\u2019t have it, its recovery secret works too.").arg(m_header.slot));
		addSpacing(8);
		m_useRecovery = addToggle("I don\u2019t have it: use its recovery secret instead");
		m_recoveryBox = new QWidget();
		QVBoxLayout *l = new QVBoxLayout(m_recoveryBox);
		l->setContentsMargins(0, Theme::px(4), 0, 0);
		l->setSpacing(Theme::px(7));
		m_recovery = EntryForm::makeInput("Recovery secret");
		m_recovery->setEchoMode(QLineEdit::Password);
		m_recovery->setPlaceholderText("40 characters, 0-9 and a-f");
		EntryForm::addShowToggle(m_recovery, "recovery secret");
		l->addWidget(EntryForm::fieldLabel("Recovery secret", m_recovery));
		l->addWidget(m_recovery);
		body()->addWidget(m_recoveryBox);
		connect(m_useRecovery, SIGNAL(toggled(bool)), this, SLOT(updateVisibility()));
		setPrimary("Touch YubiKey");
	} else {
		addText("Type the backup code you wrote down when sealing was turned on: 11 groups of 5 letters and "
			"digits. Its padlock is " + BackupSeal::fingerprintText(m_header.fingerprint) + ".");
		addSpacing(8);
		m_code = addInput("Backup code");
		m_code->setPlaceholderText("XXXXX-XXXXX-...");
		setPrimary("Open");
	}
	m_error = addError();
	setFooterNote("Signet Vibe checks the whole file before anything is written to the Signet.", "lock");
	finish(560, 460, 340);
	if (m_recovery) {
		EntryForm::styleInput(m_recovery);
		connect(m_recovery, &QLineEdit::textEdited, this, [this]() { setError(m_error, QString()); });
	}
	if (m_code) {
		connect(m_code, &QLineEdit::textEdited, this, [this]() { setError(m_error, QString()); });
		m_code->setFocus();
	}
	connect(primaryButton(), SIGNAL(clicked()), this, SLOT(apply()));
	updateVisibility();
}

OpenSealedBackupDialog::~OpenSealedBackupDialog()
{
	m_builder->cancel();
	BackupSeal::wipe(m_plain);
}

QString OpenSealedBackupDialog::sealedWith(const BackupSeal::Header &header)
{
	return header.mode == BackupSeal::MODE_YUBIKEY ? QString("sealed with your YubiKey") :
	       QString("sealed with a backup code");
}

QByteArray OpenSealedBackupDialog::takePlain()
{
	QByteArray p = m_plain;
	m_plain = QByteArray();
	return p;
}

void OpenSealedBackupDialog::updateVisibility()
{
	if (m_useRecovery) {
		bool recovery = m_useRecovery->isChecked();
		m_recoveryBox->setVisible(recovery);
		primaryButton()->setText(recovery ? "Open" : "Touch YubiKey");
		if (recovery) {
			m_recovery->setFocus();
		}
	}
	setError(m_error, QString());
}

bool OpenSealedBackupDialog::tryKey(QByteArray &key)
{
	if (!BackupSeal::fits(key, m_header)) {
		BackupSeal::wipe(key);
		setError(m_error, m_header.mode == BackupSeal::MODE_YUBIKEY ?
			 QString("That doesn\u2019t open this backup. Use the YubiKey, or the recovery secret, that "
				 "was set up when the backup was made.") :
			 QString("That isn\u2019t the backup code for this backup. Its padlock is %1.")
			 .arg(BackupSeal::fingerprintText(m_header.fingerprint)));
		return false;
	}
	bool ok = BackupSeal::open(m_file, key, &m_plain);
	BackupSeal::wipe(key);
	if (!ok) {
		setError(m_error, "The backup file is damaged or was changed, so it can\u2019t be restored. Nothing "
			 "was written to the Signet.");
		return false;
	}
	accept();
	return true;
}

void OpenSealedBackupDialog::apply()
{
	if (m_code) {
		QByteArray key;
		QString text = m_code->text();
		bool ok = BackupSeal::parseCode(text, &key);
		HwKey::wipe(text);
		if (!ok) {
			setError(m_error, "That isn\u2019t a backup code, or a letter is wrong. It has 11 groups of 5 "
				 "letters and digits.");
			m_code->setFocus();
			return;
		}
		tryKey(key);
		return;
	}
	QByteArray challenge = BackupSeal::challenge(m_header.sealSalt);
	if (m_useRecovery->isChecked()) {
		QByteArray secret;
		QString text = m_recovery->text();
		bool ok = HwKey::parseSecret(text, secret);
		HwKey::wipe(text);
		if (!ok) {
			setError(m_error, HwKey::statusMessage(HwKey::STATUS_BAD_SECRET));
			return;
		}
		QByteArray response = HwKey::softwareResponse(secret, challenge, m_header.padMode);
		HwKey::wipe(secret);
		QByteArray key = BackupSeal::keyFromResponse(response, m_header.sealSalt);
		HwKey::wipe(response);
		tryKey(key);
		return;
	}
	primaryButton()->setEnabled(false);
	m_builder->startTouch(m_header.slot, challenge);
}

void OpenSealedBackupDialog::touched(int status)
{
	primaryButton()->setEnabled(true);
	QByteArray response = m_builder->takeResponse();
	if (status != HwKey::STATUS_OK) {
		HwKey::wipe(response);
		if (status != HwKey::STATUS_CANCELED) {
			setError(m_error, HwKey::statusMessage((HwKey::Status)status, m_header.slot));
		}
		return;
	}
	QByteArray key = BackupSeal::keyFromResponse(response, m_header.sealSalt);
	HwKey::wipe(response);
	tryKey(key);
}

#include "resetdevice.h"

#include <QBoxLayout>
#include <QMessageBox>
#include <QLabel>
#include <QDialog>
#include <QCoreApplication>
#include <QProgressBar>
#include <QByteArray>
#include <algorithm>
#include <random>

#include "buttonwaitdialog.h"
#include "entryform.h"
#include "mainwindow.h"
#include "pagewidgets.h"
#include "theme.h"

#include "signetapplication.h"
#include "keygeneratorthread.h"

extern "C" {
#include "signetdev/host/signetdev.h"
}

ResetDevice::ResetDevice(bool destructive, QWidget *parent) :
	PanelDialog(destructive ? "Reset the Signet" : "Set up your Signet", "device",
		    destructive ? "Erase everything on it and start over with a new master password." :
		    "Choose the master password that unlocks it.", parent),
	m_buttonPrompt(nullptr),
	m_warningMessage(nullptr),
	m_passwordEdit_1(nullptr),
	m_passwordEdit_2(nullptr),
	m_passwordWarningMessage(nullptr),
	m_writeProgressLabel(nullptr),
	m_writeProgressBar(nullptr),
	m_randomDataProgressLabel(nullptr),
	m_randomDataProgressBar(nullptr),
	m_resetButton(nullptr),
	m_finished(false),
	m_signetdevCmdToken(-1),
	m_destructive(destructive)
{
	m_keyGenerator = new KeyGeneratorThread();
	QObject::connect(m_keyGenerator, SIGNAL(finished()), this, SLOT(keyGenerated()));

	setWindowModality(Qt::WindowModal);

	SignetApplication *app = SignetApplication::get();
	connect(app, SIGNAL(signetdevCmdResp(signetdevCmdRespInfo)),
		this, SLOT(signetdevCmdResp(signetdevCmdRespInfo)));

	connect(app, SIGNAL(signetdevGetProgressResp(signetdevCmdRespInfo, signetdev_get_progress_resp_data)),
		this, SLOT(signetdevGetProgressResp(signetdevCmdRespInfo, signetdev_get_progress_resp_data)));

	m_form = beginSection(QString());
	m_form->layout()->setContentsMargins(0, 0, 0, 0);
	m_passwordEdit_1 = addInput("New master password", true);
	addSpacing(9);
	m_passwordEdit_2 = addInput("New master password again", true);
	m_passwordWarningMessage = addError();
	addSpacing(9);
	m_authSecurityLevel = addUnlockTime(&m_securityLevelComment);
	addSpacing(12);
	m_generatingKeyLabel = addText("Making the keys\u2026");
	m_generatingKeyLabel->hide();
	endSection();

	// While the Signet erases itself and gathers random data.
	m_progress = beginSection(QString());
	m_progress->layout()->setContentsMargins(0, 0, 0, 0);
	m_writeProgressLabel = addLabel(destructive ? "Erasing the Signet" : "Clearing the Signet");
	m_writeProgressBar = new QProgressBar();
	m_writeProgressBar->setRange(0, 100);
	m_writeProgressBar->setTextVisible(false);
	m_writeProgressBar->setFixedHeight(Theme::px(8));
	m_writeProgressBar->setAccessibleName(m_writeProgressLabel->text());
	m_progress->layout()->addWidget(m_writeProgressBar);
	addSpacing(12);
	m_randomDataProgressLabel = addLabel("Gathering random data");
	m_randomDataProgressBar = new QProgressBar();
	m_randomDataProgressBar->setRange(0, 100);
	m_randomDataProgressBar->setTextVisible(false);
	m_randomDataProgressBar->setFixedHeight(Theme::px(8));
	m_randomDataProgressBar->setAccessibleName(m_randomDataProgressLabel->text());
	m_progress->layout()->addWidget(m_randomDataProgressBar);
	addSpacing(12);
	addText("Keep the Signet plugged in. This takes a minute or two.");
	endSection();
	m_progress->hide();

	m_doneText = addText(QString());
	m_doneText->hide();

	setPrimary(destructive ? "Reset" : "Set up", destructive ? ThemeButton::DangerPrimary : ThemeButton::Primary);
	m_resetButton = primaryButton();
	setFooterNote("You\u2019ll hold the Signet\u2019s button to confirm.");
	finish(560, 600, 440);
	styleBars();

	connect(m_passwordEdit_1, SIGNAL(textEdited(QString)), this, SLOT(passwordTextChanged(QString)));
	connect(m_passwordEdit_2, SIGNAL(textEdited(QString)), this, SLOT(passwordTextChanged(QString)));
	connect(m_resetButton, SIGNAL(clicked()), this, SLOT(reset()));
	connect(Theme::Notifier::get(), &Theme::Notifier::changed, this, [this]() { styleBars(); });
	updateButton();
	m_passwordEdit_1->setFocus();
}

void ResetDevice::styleBars()
{
	const Theme::Palette &c = Theme::colors();
	QString css = QString("QProgressBar { background: %1; border: none; border-radius: %2px; } "
			      "QProgressBar::chunk { background: %3; border-radius: %2px; }")
		      .arg(c.midlight.name()).arg(Theme::px(4)).arg(Theme::accent().name());
	m_writeProgressBar->setStyleSheet(css);
	m_randomDataProgressBar->setStyleSheet(css);
}

void ResetDevice::updateButton()
{
	if (m_finished) {
		return;
	}
	m_resetButton->setEnabled(m_passwordEdit_1->isEnabled() && !m_passwordEdit_1->text().isEmpty() &&
				  !m_passwordEdit_2->text().isEmpty());
}

void ResetDevice::setInputsEnabled(bool enabled)
{
	m_passwordEdit_1->setEnabled(enabled);
	m_passwordEdit_2->setEnabled(enabled);
	m_authSecurityLevel->setEnabled(enabled);
	updateButton();
}

void ResetDevice::passwordTextChanged(QString)
{
	m_passwordWarningMessage->hide();
	updateButton();
}

void ResetDevice::keyGenerated()
{
	std::random_device rd;
	m_generatingKeyLabel->hide();
	m_buttonPrompt = new ButtonWaitDialog(m_destructive ? "Reset the Signet" : "Set up your Signet", m_destructive ? "reset your Signet" : "set up your Signet", this, true);
	connect(m_buttonPrompt, SIGNAL(finished(int)), this, SLOT(resetButtonPromptFinished(int)));
	m_buttonPrompt->show();

	u8 rand_data[INIT_RAND_DATA_SZ];
	int sz = sizeof(rand_data);
	for (int i = 0; i < sz; i += sizeof(unsigned int)) {
		unsigned int x = rd();
		memcpy(rand_data + i, &x,
		       std::min((int)sizeof(unsigned int), sz - i));
	}
	::signetdev_begin_initialize_device(nullptr, &m_signetdevCmdToken,
                        (const u8 *)m_keyGenerator->getKey().data(), m_keyGenerator->getKey().length(),
                        (const u8 *)m_keyGenerator->getHashfn().data(), m_keyGenerator->getHashfn().length(),
                        (const u8 *)m_keyGenerator->getSalt().data(), m_keyGenerator->getSalt().length(),
                        rand_data, sizeof(rand_data));
}

void ResetDevice::reset()
{
	if (m_passwordEdit_1->text() != m_passwordEdit_2->text()) {
		setError(m_passwordWarningMessage, "The passwords don\u2019t match. Type them again.");
		m_passwordEdit_1->setText("");
		m_passwordEdit_2->setText("");
		m_passwordEdit_1->setFocus();
		updateButton();
		return;
	}
	m_passwd = m_passwordEdit_1->text();
	setInputsEnabled(false);
	m_generatingKeyLabel->show();
	std::random_device rd;

	QByteArray hashfn;
	QByteArray salt;

	hashfn.resize(HASH_FN_SZ);
	hashfn.data()[0] = 1;
	hashfn.data()[1] = 11 + m_authSecurityLevel->currentData().toInt();
	hashfn.data()[2] = 8;
	hashfn.data()[3] = 0;
	hashfn.data()[4] = 1;

	salt.resize(SALT_SZ_V2);
	for (int i = 0; i < (SALT_SZ_V2/4); i++) {
		*((uint32_t *)(salt.data() + (i*4))) = rd();
	}
	m_keyGenerator->setParams(m_passwd, hashfn, salt, AES_256_KEY_SIZE);
	m_keyGenerator->start();
}

void ResetDevice::signetdevCmdResp(signetdevCmdRespInfo info)
{
	int code = info.resp_code;

	if (m_signetdevCmdToken != info.token) {
		return;
	}
	m_signetdevCmdToken = -1;

	if (m_buttonPrompt)
		m_buttonPrompt->done(QMessageBox::Ok);

	switch (code) {
	case OKAY:
		m_form->hide();
		m_progress->show();
		cancelButton()->hide();
		m_resetButton->hide();
		setFooterNote(QString());
		setSubtitle(m_destructive ? "Erasing everything and starting over." : "Getting it ready.");
		::signetdev_get_progress(NULL, &m_signetdevCmdToken, 0, DS_INITIALIZING);
		break;
	case BUTTON_PRESS_TIMEOUT:
	case BUTTON_PRESS_CANCELED:
		setInputsEnabled(true);
		break;
	case SIGNET_ERROR_DISCONNECT:
	case SIGNET_ERROR_QUIT:
		break;
	default: {
		emit abort();
	}
	break;
	}
}

void ResetDevice::signetdevGetProgressResp(signetdevCmdRespInfo info, signetdev_get_progress_resp_data data)
{
	if (info.token != m_signetdevCmdToken) {
		return;
	}
	m_signetdevCmdToken = -1;
	int resp_code = info.resp_code;

	switch (resp_code) {
	case OKAY:
		if (data.n_components < 2) {
			m_writeProgressBar->setRange(0, data.total_progress_maximum);
			m_writeProgressBar->setValue(data.total_progress);
			m_writeProgressBar->update();
		} else {
			m_writeProgressBar->setRange(0, data.progress_maximum[0]);
			m_writeProgressBar->setValue(data.progress[0]);
			m_writeProgressBar->update();
			m_randomDataProgressBar->setRange(0, data.progress_maximum[1]);
			m_randomDataProgressBar->setValue(data.progress[1]);
			m_randomDataProgressBar->update();
		}
		::signetdev_get_progress(nullptr, &m_signetdevCmdToken, data.total_progress, DS_INITIALIZING);
		break;
	case INVALID_STATE: {
		SignetApplication *app = SignetApplication::get();
		app->setSalt(m_keyGenerator->getSalt());
		app->setHashfn(m_keyGenerator->getHashfn());
		// Done: say so here, and Continue goes on to unlocking.
		m_finished = true;
		m_progress->hide();
		setSubtitle(QString());
		m_doneText->setText(m_destructive ?
			"Your Signet is reset and empty. Unlock it with your new master password." :
			"Your Signet is ready. Unlock it with your new master password.");
		m_doneText->show();
		setTitle(m_destructive ? "The Signet is reset" : "Your Signet is set up");
		setPrimary("Continue");
		m_resetButton->setEnabled(true);
		disconnect(m_resetButton, SIGNAL(clicked()), this, SLOT(reset()));
		connect(m_resetButton, SIGNAL(clicked()), this, SLOT(resetDeviceFinalize()));
		m_resetButton->setFocus();
	}
	break;
	case SIGNET_ERROR_DISCONNECT:
	case SIGNET_ERROR_QUIT:
		close();
		return;
	default:
		abort();
		return;
	}
}

void ResetDevice::resetButtonPromptFinished(int code)
{
	if (code != QMessageBox::Ok) {
		m_generatingKeyLabel->hide();
		setInputsEnabled(true);
		::signetdev_cancel_button_wait();
	}
	m_buttonPrompt->deleteLater();
	m_buttonPrompt = nullptr;
}

void ResetDevice::resetDeviceFinalize()
{
	emit enterDeviceState(SignetApplication::STATE_LOGGED_OUT);
	close();
}

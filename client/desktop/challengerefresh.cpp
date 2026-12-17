#include "challengerefresh.h"

extern "C" {
#include "signetdev/host/signetdev.h"
};

#include <QMessageBox>
#include <QPointer>
#include <QWidget>

#include "paneldialog.h"

#include "buttonwaitdialog.h"
#include "touchprompt.h"
#include "hwkey/loginkey.h"
#include "hwkey/rekey.h"

namespace {
const char TITLE[] = "Refresh the YubiKey challenge";
}

ChallengeRefresh::ChallengeRefresh(QWidget *parent, const QString &password,
				   const QByteArray &loginKey, int daysSinceLast) :
	QObject(parent),
	m_parent(parent),
	m_password(password),
	m_loginKey(loginKey),
	m_days(daysSinceLast),
	m_slot(0),
	m_rekey(new HwKey::Rekey(this)),
	m_signetdevCmdToken(-1),
	m_done(false)
{
	connect(m_rekey, SIGNAL(finished(int)), this, SLOT(keysReady(int)));
	TouchPrompt::attach(m_rekey->builder(), parent, TITLE,
			    "After that, hold the button on your Signet to confirm.");
	connect(SignetApplication::get(), SIGNAL(signetdevCmdResp(signetdevCmdRespInfo)),
		this, SLOT(signetdevCmdResp(signetdevCmdRespInfo)));
}

ChallengeRefresh::~ChallengeRefresh()
{
	m_done = true;
	m_rekey->cancel();
	if (m_buttonDialog) {
		m_buttonDialog->deleteLater();
	}
	wipeSecrets();
}

void ChallengeRefresh::wipeSecrets()
{
	HwKey::wipe(m_password);
	HwKey::wipe(m_loginKey);
}

void ChallengeRefresh::done()
{
	if (m_done) {
		return;
	}
	m_done = true;
	wipeSecrets();
	emit finished();
}

void ChallengeRefresh::start()
{
	SignetApplication *app = SignetApplication::get();
	HwKey::ScryptParams scrypt;
	HwKey::Config cfg;
	if (!HwKey::parseHashfn(app->getHashfn(), scrypt, cfg) || !cfg.required) {
		done();
		return;
	}
	m_slot = cfg.slot;

	PanelDialog box(TITLE, "lock",
		m_days == 1 ? QString("Last done yesterday on this computer.") :
		QString("Last done %1 days ago on this computer.").arg(m_days), m_parent);
	box.setWindowModality(Qt::WindowModal);
	box.addText("You\u2019ll touch your YubiKey once, then hold the button on your Signet. Your "
		    "password and all your YubiKeys stay the same, and your backup YubiKeys keep working.");
	box.addSpacing(6);
	box.addText("After this, an answer your YubiKey gave before can no longer unlock this Signet.");
	box.cancelButton()->setText("Later");
	box.setPrimary("Refresh now");
	connect(box.primaryButton(), SIGNAL(clicked()), &box, SLOT(accept()));
	box.finish(520, 330, 300);
	box.primaryButton()->setFocus();
	QPointer<ChallengeRefresh> self(this);
	int result = box.exec();
	if (!self || m_done) {
		return; // went away (e.g. the Signet was unplugged) while asking
	}
	if (result != QDialog::Accepted) {
		done();
		return;
	}

	HwKey::Rekey::Request req;
	req.oldKey = m_loginKey;
	req.oldHashfn = app->getHashfn();
	req.oldSalt = app->getSalt();
	req.newPassword = m_password;
	req.newScrypt = scrypt;
	req.newRequired = true;
	req.newSlot = cfg.slot;
	req.knownPadMode = cfg.padMode;
	req.proof = HwKey::Rekey::PROOF_NONE; // same key and slot as now
	req.keyLength = app->getKeyLength();
	req.refresh = true;
	wipeSecrets(); // the request holds the only copies now
	m_rekey->start(req);
	HwKey::wipe(req.oldKey);
	HwKey::wipe(req.newPassword);
}

void ChallengeRefresh::keysReady(int status)
{
	if (m_done) {
		return;
	}
	if (status != HwKey::STATUS_OK) {
		if (status != HwKey::STATUS_CANCELED) {
			SignetApplication::messageBoxError(QMessageBox::Warning, TITLE,
				HwKey::statusMessage((HwKey::Status)status, m_slot) +
				"\n\nNothing was changed. You\u2019ll be asked again next time you unlock.", m_parent);
		}
		done();
		return;
	}
	QByteArray oldKey = m_rekey->takeOldKey();
	QByteArray newKey = m_rekey->takeNewKey();
	m_newHashfn = m_rekey->newHashfn();
	m_newSalt = m_rekey->newSalt();
	m_buttonDialog = new ButtonWaitDialog(TITLE, "refresh the YubiKey challenge", m_parent, true);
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

void ChallengeRefresh::buttonDialogFinished(int code)
{
	if (code != QMessageBox::Ok) {
		// The Signet answers with BUTTON_PRESS_CANCELED.
		::signetdev_cancel_button_wait();
	}
}

void ChallengeRefresh::signetdevCmdResp(signetdevCmdRespInfo info)
{
	if (m_signetdevCmdToken == -1 || m_signetdevCmdToken != info.token) {
		return;
	}
	m_signetdevCmdToken = -1;
	if (m_buttonDialog) {
		m_buttonDialog->done(QMessageBox::Ok);
		m_buttonDialog->deleteLater();
		m_buttonDialog = nullptr;
	}

	switch (info.resp_code) {
	case OKAY:
		SignetApplication::get()->setHashfn(m_newHashfn);
		SignetApplication::get()->setSalt(m_newSalt);
		emit refreshed();
		emit notify("YubiKey challenge refreshed",
			    "Backups made before now use the old one until you back up again.");
		break;
	case BAD_PASSWORD:
		SignetApplication::messageBoxError(QMessageBox::Warning, TITLE,
			"The Signet didn\u2019t accept the refresh, so nothing was changed.", m_parent);
		break;
	case BUTTON_PRESS_TIMEOUT:
	case BUTTON_PRESS_CANCELED:
		SignetApplication::messageBoxError(QMessageBox::Information, TITLE,
			"The Signet\u2019s button wasn\u2019t pressed, so nothing was changed. You\u2019ll be asked again "
			"next time you unlock.", m_parent);
		break;
	case SIGNET_ERROR_DISCONNECT:
	case SIGNET_ERROR_QUIT:
		break;
	default:
		emit abort();
		break;
	}
	done();
}

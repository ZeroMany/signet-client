#include "loginkeybuilder.h"
#include "loginkey.h"

#include <QElapsedTimer>

namespace HwKey {

LoginKeyJob::~LoginKeyJob()
{
	wipe(password);
	wipe(recoverySecret);
	wipe(key);
	wipe(response);
}

bool LoginKeyJob::pause(int ms)
{
	QElapsedTimer t;
	t.start();
	while (t.elapsed() < ms) {
		if (canceled.loadAcquire()) {
			return false;
		}
		QThread::msleep(20);
	}
	return !canceled.loadAcquire();
}

Status LoginKeyJob::touch(int slot, const QByteArray &challenge, QByteArray &response)
{
	if (!pause(pauseBeforeMs)) {
		return STATUS_CANCELED;
	}
	emit touchNeeded(slot);
	// A slot that requires a touch makes the key blink and report that it
	// is waiting; that report is proof enough. Without it, an answer that
	// comes back faster than a person can react means either the slot
	// doesn't require a touch, or a finger was already on the key (easy
	// to do when one touch follows another). Ask once more after a pause
	// before deciding.
	for (int attempt = 0; attempt < 2; attempt++) {
		bool waited = false;
		QElapsedTimer timer;
		timer.start();
		Status s = responder()->challengeResponse(slot, challenge, response, &serial,
							  &canceled, &waited);
		if (s != STATUS_OK) {
			wipe(response);
			return s;
		}
		if (waited || timer.elapsed() >= minimumTouchMs()) {
			return STATUS_OK;
		}
		wipe(response);
		if (attempt == 0) {
			emit touchAgain(slot);
			if (!pause(retryPauseMs())) {
				return STATUS_CANCELED;
			}
		}
	}
	return STATUS_TOUCH_NOT_REQUIRED;
}

void LoginKeyJob::run()
{
	status = STATUS_ERROR;

	if (kind == TOUCH) {
		status = touch(slot, challenge, response);
		return;
	}

	ScryptParams scrypt;
	Config cfg;
	if (!parseHashfn(hashfn, scrypt, cfg)) {
		wipe(password);
		status = hashfnTooWeak(hashfn) ? STATUS_WEAK_SETTINGS : STATUS_BAD_SETTINGS;
		return;
	}

	QByteArray pwKey;
	passwordKey(password, hashfn, salt, keyLength, pwKey);
	wipe(password);
	if (pwKey.isEmpty()) {
		status = STATUS_BAD_SETTINGS;
		return;
	}

	if (kind == PASSWORD_KEY || !cfg.required) {
		key = pwKey;
		pwKey.clear(); // `key` now holds the only copy
		status = STATUS_OK;
		return;
	}

	if (canceled.loadAcquire()) {
		wipe(pwKey);
		status = STATUS_CANCELED;
		return;
	}

	// The newer recipe makes the challenge from the scrambled password
	// too, so the YubiKey is asked only after scrypt has run.
	QByteArray ch = challengeFor(cfg, salt, pwKey);
	if (ch.size() != CHALLENGE_SIZE) {
		wipe(pwKey);
		wipe(recoverySecret);
		status = STATUS_BAD_SETTINGS;
		return;
	}
	QByteArray resp;
	Status s;
	if (!recoverySecret.isEmpty()) {
		resp = softwareResponse(recoverySecret, ch, cfg.padMode);
		s = resp.size() == RESPONSE_SIZE ? STATUS_OK : STATUS_BAD_SECRET;
	} else {
		s = touch(cfg.slot, ch, resp);
	}
	wipe(recoverySecret);
	if (s == STATUS_OK) {
		key = combine(pwKey, resp, keyLength);
		if (key.isEmpty()) {
			s = STATUS_ERROR;
		}
	}
	wipe(pwKey);
	wipe(resp);
	status = s;
}

LoginKeyBuilder::LoginKeyBuilder(QObject *parent) :
	QObject(parent),
	m_job(nullptr),
	m_serial(0)
{
}

LoginKeyBuilder::~LoginKeyBuilder()
{
	dropJob();
	wipe(m_key);
	wipe(m_response);
}

void LoginKeyBuilder::launch(LoginKeyJob *job)
{
	dropJob();
	wipe(m_key);
	wipe(m_response);
	m_serial = 0;
	m_job = job;
	connect(job, SIGNAL(touchNeeded(int)), this, SLOT(jobTouchNeeded(int)), Qt::QueuedConnection);
	connect(job, SIGNAL(touchAgain(int)), this, SLOT(jobTouchAgain(int)), Qt::QueuedConnection);
	connect(job, SIGNAL(finished()), this, SLOT(jobFinished()), Qt::QueuedConnection);
	// The job always cleans itself up, even if this builder is gone.
	connect(job, SIGNAL(finished()), job, SLOT(deleteLater()));
	job->start();
}

void LoginKeyBuilder::dropJob()
{
	if (m_job) {
		m_job->canceled.storeRelease(1);
		disconnect(m_job, nullptr, this, nullptr);
		m_job = nullptr;
	}
}

void LoginKeyBuilder::start(const QString &password, const QByteArray &hashfn, const QByteArray &salt,
			    int keyLength, const QByteArray &recoverySecret)
{
	LoginKeyJob *job = new LoginKeyJob();
	job->kind = LoginKeyJob::FULL_LOGIN_KEY;
	job->password = password;
	job->hashfn = hashfn;
	job->salt = salt;
	job->keyLength = keyLength;
	job->recoverySecret = recoverySecret;
	launch(job);
}

void LoginKeyBuilder::startPasswordKey(const QString &password, const QByteArray &hashfn,
				       const QByteArray &salt, int keyLength)
{
	LoginKeyJob *job = new LoginKeyJob();
	job->kind = LoginKeyJob::PASSWORD_KEY;
	job->password = password;
	job->hashfn = hashfn;
	job->salt = salt;
	job->keyLength = keyLength;
	launch(job);
}

void LoginKeyBuilder::startTouch(int slot, const QByteArray &challenge, int pauseBeforeMs)
{
	LoginKeyJob *job = new LoginKeyJob();
	job->kind = LoginKeyJob::TOUCH;
	job->slot = slot;
	job->challenge = challenge;
	job->pauseBeforeMs = pauseBeforeMs;
	launch(job);
}

void LoginKeyBuilder::cancel()
{
	if (m_job) {
		dropJob();
		emit finished(STATUS_CANCELED);
	}
}

void LoginKeyBuilder::jobTouchNeeded(int slot)
{
	// Ignore a late message from a job that was canceled.
	if (sender() == m_job) {
		emit touchNeeded(slot);
	}
}

void LoginKeyBuilder::jobTouchAgain(int slot)
{
	if (sender() == m_job) {
		emit touchAgain(slot);
	}
}

void LoginKeyBuilder::jobFinished()
{
	LoginKeyJob *job = qobject_cast<LoginKeyJob *>(sender());
	if (!job || job != m_job) {
		return;
	}
	m_job = nullptr;
	int status = job->status;
	if (status == STATUS_OK) {
		m_key = job->key;
		m_response = job->response;
		m_serial = job->serial;
	}
	wipe(job->key);
	wipe(job->response);
	emit finished(status);
}

QByteArray LoginKeyBuilder::takeKey()
{
	QByteArray k = m_key;
	m_key = QByteArray();
	return k;
}

QByteArray LoginKeyBuilder::takeResponse()
{
	QByteArray r = m_response;
	m_response = QByteArray();
	return r;
}

} // namespace HwKey

#include "signetdevicemanager.h"
#include "signetapplication.h"
#include "phoneentrymodel.h"
#include "phonesecurity.h"
#include "phoneui.h"
#include "hwkey/loginkey.h"
#include "hwkey/loginkeybuilder.h"


#include <QEvent>
#include <QGuiApplication>
#include <QQmlContext>
#include <QStringLiteral>
#include <QList>
#include <QVector>

namespace {

// Lock the Signet after this long without the app being used.
const int IDLE_LOCK_MS = 2 * 60 * 1000;

SignetDeviceManager *g_manager = nullptr;
// Non-zero while the Signet is unlocked. Read from Android's main thread.
QAtomicInt g_unlocked(0);

}

void SignetDeviceManager::phoneScreenLocked()
{
	if (g_unlocked.fetchAndStoreOrdered(0)) {
		// The Signet forgets its vault key at once. The answer is ignored
		// (its token is unknown to the app).
		int token = -1;
		::signetdev_logout(nullptr, &token);
	}
	if (g_manager) {
		QMetaObject::invokeMethod(g_manager, "screenLocked", Qt::QueuedConnection);
	}
}

void SignetDeviceManager::screenLocked()
{
	m_keyBuilder->cancel();
	if (m_deviceState == SignetApplication::STATE_LOGGED_IN ||
	    m_deviceState == SignetApplication::STATE_LOGGED_IN_LOADING_ACCOUNTS) {
		// Already logged out on the Signet by phoneScreenLocked().
		m_signetdevCmdToken = -1;
		m_copyUid = -1;
		m_lockReason = LOCK_PHONE;
		enterDeviceState(SignetApplication::STATE_LOGGED_OUT);
	} else if (m_deviceState == SignetApplication::STATE_LOGGED_OUT && m_signetdevCmdToken != -1) {
		// A login is waiting for the Signet's button.
		m_lockWhenUnlocked = true;
	}
}

SignetDeviceManager::SignetDeviceManager(QQmlApplicationEngine &engine, QObject *parent) :
	QObject(parent),
	m_deviceState(SignetApplication::STATE_INVALID),
	m_signetdevCmdToken(-1),
	m_qmlEngine(engine),
	m_keyBuilder(new HwKey::LoginKeyBuilder(this)),
	m_hwKeyRequired(false),
	m_lockWhenUnlocked(false),
	m_hwKeySlot(0),
	m_lockReason(LOCK_NONE),
	m_copyUid(-1),
	m_buttonCanceled(false),
	m_model(new PhoneEntryModel(this)),
	m_folderModel(new PhoneFolderModel(this)),
	m_ui(nullptr),
	m_loadingProgress(nullptr),
	m_entriesLoaded(0),
	m_entriesUnreadable(0)
{
	SignetApplication *app = SignetApplication::get();

	// Made in main.cpp, before the first screen.
	m_ui = qobject_cast<PhoneUi *>(m_qmlEngine.rootContext()->contextProperty("phoneUi").value<QObject *>());
	m_qmlEngine.rootContext()->setContextProperty("entryModel", m_model);
	m_qmlEngine.rootContext()->setContextProperty("folderModel", m_folderModel);

	connect(m_keyBuilder, SIGNAL(touchNeeded(int)), this, SLOT(keyBuilderTouchNeeded(int)));
	connect(m_keyBuilder, SIGNAL(touchAgain(int)), this, SLOT(keyBuilderTouchAgain(int)));
	connect(m_keyBuilder, SIGNAL(finished(int)), this, SLOT(keyBuilderFinished(int)));

	QObject *mainLoader = findQMLObject("mainLoader");
	connect(mainLoader, SIGNAL(loaded()), this, SLOT(loaded()));
	app->setAsyncListener(this);

	connect(app, SIGNAL(deviceOpened(enum signetdev_device_type)), this, SLOT(deviceTypeOpened(enum signetdev_device_type)));
	connect(app, SIGNAL(deviceClosed()), this, SLOT(deviceClosed()));
	connect(app, SIGNAL(signetdevCmdResp(signetdevCmdRespInfo)),
		this, SLOT(signetdevCmdResp(signetdevCmdRespInfo)));
	connect(app, SIGNAL(signetdevStartupResp(signetdevCmdRespInfo, signetdev_startup_resp_data)),
		this, SLOT(signetdevStartupResp(signetdevCmdRespInfo, signetdev_startup_resp_data)));
	connect(app, SIGNAL(signetdevReadAllUIdsResp(signetdevCmdRespInfo, int, QByteArray, QByteArray)),
		this, SLOT(signetdevReadAllUIdsResp(signetdevCmdRespInfo, int, QByteArray, QByteArray)));
	connect(app, SIGNAL(signetdevReadUIdResp(signetdevCmdRespInfo, QByteArray, QByteArray)),
		this, SLOT(signetdevReadUIdResp(signetdevCmdRespInfo, QByteArray, QByteArray)));
	connect(app, SIGNAL(signetdevEvent(int)), this, SLOT(signetdevEvent(int)));
	connect(app, SIGNAL(signetdevTimerEvent(int)), this, SLOT(signetdevTimerEvent(int)));
	connect(app, SIGNAL(connectionError()), this, SLOT(connectionError()));

	QObject::connect(&m_connectingTimer, SIGNAL(timeout()), this, SLOT(connectingTimer()));

	m_idleTimer.setSingleShot(true);
	m_idleTimer.setInterval(IDLE_LOCK_MS);
	connect(&m_idleTimer, SIGNAL(timeout()), this, SLOT(idleTimeout()));
	m_sinceLastUse.start();
	qApp->installEventFilter(this);
	// Qt pauses while the app is in the background, so its timers don't
	// run then. Check the time again when the app comes back.
	connect(qApp, &QGuiApplication::applicationStateChanged,
		this, &SignetDeviceManager::applicationStateChanged);

	g_manager = this;

	enterDeviceState(SignetApplication::STATE_CONNECTING);
	int rc = signetdev_open_connection();
	if (rc == 0) {
		deviceOpened();
	}
}

SignetDeviceManager::~SignetDeviceManager()
{
	g_manager = nullptr;
	g_unlocked.storeRelease(0);
	clearEntries();
	PhoneSecurity::clearClipboard();
}

bool SignetDeviceManager::eventFilter(QObject *obj, QEvent *event)
{
	switch (event->type()) {
	case QEvent::MouseButtonPress:
	case QEvent::TouchBegin:
	case QEvent::KeyPress:
		m_sinceLastUse.restart();
		if (m_deviceState == SignetApplication::STATE_LOGGED_IN) {
			m_idleTimer.start();
		}
		break;
	default:
		break;
	}
	return QObject::eventFilter(obj, event);
}

void SignetDeviceManager::idleTimeout()
{
	if (m_deviceState == SignetApplication::STATE_LOGGED_IN) {
		lockSignal();
		m_lockReason = LOCK_IDLE;
	}
}

void SignetDeviceManager::applicationStateChanged(Qt::ApplicationState state)
{
	if (state == Qt::ApplicationActive && m_deviceState == SignetApplication::STATE_LOGGED_IN &&
	    m_sinceLastUse.elapsed() >= IDLE_LOCK_MS) {
		lockSignal();
		m_lockReason = LOCK_IDLE;
	}
}

void SignetDeviceManager::connectingTimer()
{
	setLoaderSource("no_device.qml");
}

void SignetDeviceManager::deviceTypeOpened(enum signetdev_device_type type)
{
	Q_UNUSED(type);
	if (m_ui) {
		// Every model, the Signet HC too, is shown as plain "Signet".
		m_ui->setDeviceName(QString("Signet"));
	}
	deviceOpened();
}

void SignetDeviceManager::deviceOpened()
{
	m_connectingTimer.stop();
	::signetdev_startup(nullptr, &m_signetdevCmdToken);
}

void SignetDeviceManager::connectionError()
{
	m_keyBuilder->cancel();
	enterDeviceState(SignetApplication::STATE_CONNECTING);
	int rc = signetdev_open_connection();
	if (rc == 0) {
		deviceOpened();
	}
}

void SignetDeviceManager::deviceClosed()
{
	// The Signet was unplugged: forget everything read from it.
	m_keyBuilder->cancel();
	m_signetdevCmdToken = -1;
	m_copyUid = -1;
	m_lockReason = LOCK_NONE;
	enterDeviceState(SignetApplication::STATE_CONNECTING);
}

QObject *SignetDeviceManager::findQMLObject(QString name)
{
	QObject *ret = nullptr;
	for (auto o : m_qmlEngine.rootObjects()) {
		ret = o->findChild<QObject *>(name);
		if (ret)
			break;
	}
	return ret;
}

QObject *SignetDeviceManager::loginComponent()
{
	QObject *loader = findQMLObject("mainLoader");
	return loader ? loader->findChild<QObject *>("loginComponent") : nullptr;
}

QObject *SignetDeviceManager::unlockedItem()
{
	QObject *loader = findQMLObject("mainLoader");
	return loader ? loader->findChild<QObject *>("unlockedItem") : nullptr;
}

// The QML functions called from here all take two arguments.
void SignetDeviceManager::callQml(QObject *obj, const char *function, const QVariant &a, const QVariant &b)
{
	if (obj) {
		QMetaObject::invokeMethod(obj, function, Q_ARG(QVariant, a), Q_ARG(QVariant, b));
	}
}

void SignetDeviceManager::clearEntries()
{
	m_model->clear();
	m_folderModel->clear();
	for (auto e : m_entries) {
		e->clearSecrets();
		delete e;
	}
	m_entries.clear();
}

account *SignetDeviceManager::findAccount(int uid) const
{
	for (auto e : m_entries) {
		if (e->id == uid && e->type == ESDB_TYPE_ACCOUNT) {
			return static_cast<account *>(e);
		}
	}
	return nullptr;
}

// Gives the list what it shows: names, usernames, websites and folders.
// Never the passwords.
void SignetDeviceManager::showEntries()
{
	QVector<PhoneEntry> rows;
	rows.reserve(m_entries.size());
	for (auto e : m_entries) {
		if (e->type != ESDB_TYPE_ACCOUNT) {
			continue;
		}
		account *a = static_cast<account *>(e);
		PhoneEntry row;
		row.uid = a->id;
		row.title = a->getTitle();
		row.user = a->userName.isEmpty() ? a->email : a->userName;
		row.url = a->url;
		row.folder = a->getPath();
		rows.append(row);
	}
	m_model->setEntries(rows);
	m_folderModel->setEntries(rows);
}

void SignetDeviceManager::setLoaderSource(QString str)
{
	QObject *mainLoader = findQMLObject("mainLoader");
	if (mainLoader) {
		mainLoader->setProperty("source", QUrl("qrc:/" + str));
	}
}

void SignetDeviceManager::updateHardwareKeyInfo()
{
	QByteArray hashfn = SignetApplication::get()->getHashfn();
	HwKey::ScryptParams scrypt;
	HwKey::Config cfg;
	// If the settings are damaged, the unlock attempt says so.
	HwKey::parseHashfn(hashfn, scrypt, cfg);
	m_hwKeyRequired = cfg.required || (!hashfn.isEmpty() &&
					   (unsigned char)hashfn.at(0) == HwKey::HASHFN_SCRYPT_YUBIKEY);
	m_hwKeySlot = cfg.slot;
	callQml(loginComponent(), "setHardwareKey", m_hwKeyRequired, m_hwKeySlot);
}

void SignetDeviceManager::loaded()
{
	m_qmlEngine.clearComponentCache();
	QObject *loader = findQMLObject("mainLoader");
	if (!loader) {
		return;
	}
	switch (m_deviceState) {
	case SignetApplication::STATE_LOGGED_OUT: {
		QObject *login = loader->findChild<QObject *>("loginComponent");
		if (login) {
			connect(login, SIGNAL(loginSignal(QString, bool, QString)),
				this, SLOT(loginSignal(QString, bool, QString)));
			connect(login, SIGNAL(cancelTouchSignal()), this, SLOT(cancelTouchSignal()));
			connect(login, SIGNAL(cancelButtonSignal()), this, SLOT(cancelButtonSignal()));
			updateHardwareKeyInfo();
			QString note;
			switch (m_lockReason) {
			case LOCK_BUTTON:
				note = "Your Signet is locked. The clipboard was cleared.";
				break;
			case LOCK_PHONE:
				note = "The phone was locked, so your Signet locked too. Unlock it again to see your accounts.";
				break;
			case LOCK_IDLE:
				note = "Your Signet locked itself after 2 minutes without use. The clipboard was cleared.";
				break;
			default:
				break;
			}
			m_lockReason = LOCK_NONE;
			if (!note.isEmpty()) {
				callQml(login, "setLockNote", note);
			}
		}
		} break;
	case SignetApplication::STATE_LOGGED_IN_LOADING_ACCOUNTS: {
		m_loadingProgress = loader->findChild<QObject *>("loadingProgress");
		m_entriesLoaded = 0;
		m_entriesUnreadable = 0;
		::signetdev_read_all_uids(nullptr, &m_signetdevCmdToken, 1);
		} break;
	case SignetApplication::STATE_LOGGED_IN: {
		QObject *unlocked = loader->findChild<QObject *>("unlockedItem");
		if (unlocked) {
			connect(unlocked, SIGNAL(lockSignal()), this, SLOT(lockSignal()));
			connect(unlocked, SIGNAL(copyUsernameSignal(int)), this, SLOT(copyUsernameSignal(int)));
			connect(unlocked, SIGNAL(copyPasswordSignal(int)), this, SLOT(copyPasswordSignal(int)));
			connect(unlocked, SIGNAL(cancelButtonSignal()), this, SLOT(cancelButtonSignal()));
			connect(unlocked, SIGNAL(clearClipboardSignal()), this, SLOT(clearClipboardSignal()));
			if (m_entriesUnreadable) {
				callQml(unlocked, "showNote",
					QString("%1 %2 couldn't be read and %3 not shown. They were left untouched on the Signet.")
					.arg(m_entriesUnreadable)
					.arg(m_entriesUnreadable == 1 ? "entry" : "entries")
					.arg(m_entriesUnreadable == 1 ? "is" : "are"), true);
			}
		}
		} break;
	case SignetApplication::STATE_UNINITIALIZED: {
		QObject *item = loader->findChild<QObject *>("uninitializedItem");
		if (item) {
			connect(item, SIGNAL(retrySignal()), this, SLOT(retrySignal()));
		}
		} break;
	default:
		break;
	}
}

void SignetDeviceManager::loginSignal(QString password, bool useRecovery, QString recoverySecret)
{
	if (m_keyBuilder->busy() || m_deviceState != SignetApplication::STATE_LOGGED_OUT) {
		HwKey::wipe(password);
		HwKey::wipe(recoverySecret);
		return;
	}
	updateHardwareKeyInfo();
	QByteArray secret;
	if (m_hwKeyRequired && useRecovery) {
		bool ok = HwKey::parseSecret(recoverySecret, secret);
		HwKey::wipe(recoverySecret);
		if (!ok) {
			HwKey::wipe(password);
			callQml(loginComponent(), "loginFailed", HwKey::statusMessage(HwKey::STATUS_BAD_SECRET));
			return;
		}
	}
	HwKey::wipe(recoverySecret);
	callQml(loginComponent(), "setBusy", true, QString("Unlocking..."));
	SignetApplication *app = SignetApplication::get();
	m_keyBuilder->start(password, app->getHashfn(), app->getSalt(), app->getKeyLength(), secret);
	HwKey::wipe(password);
	HwKey::wipe(secret);
}

void SignetDeviceManager::cancelTouchSignal()
{
	m_keyBuilder->cancel();
}

void SignetDeviceManager::cancelButtonSignal()
{
	// The Signet stops waiting and answers BUTTON_PRESS_CANCELED.
	if (m_signetdevCmdToken != -1) {
		m_buttonCanceled = true;
		::signetdev_cancel_button_wait();
	}
}

void SignetDeviceManager::retrySignal()
{
	if (m_signetdevCmdToken != -1) {
		return;
	}
	enterDeviceState(SignetApplication::STATE_CONNECTING);
	::signetdev_startup(nullptr, &m_signetdevCmdToken);
}

// The Signet counts down the seconds it waits for its button.
void SignetDeviceManager::signetdevTimerEvent(int seconds)
{
	if (m_deviceState == SignetApplication::STATE_LOGGED_OUT) {
		callQml(loginComponent(), "setButtonSeconds", seconds);
	} else if (m_deviceState == SignetApplication::STATE_LOGGED_IN) {
		callQml(unlockedItem(), "setButtonSeconds", seconds);
	}
}

void SignetDeviceManager::keyBuilderTouchNeeded(int slot)
{
	callQml(loginComponent(), "showTouchPrompt",
		QString("Hold it flat against the back of the phone, near the top, until the phone buzzes "
			"(slot %1). Keep the Signet plugged in. If the YubiKey is plugged in over USB instead, "
			"touch it when it blinks.").arg(slot), false);
}

void SignetDeviceManager::keyBuilderTouchAgain(int slot)
{
	callQml(loginComponent(), "showTouchPrompt",
		QString("That answer came too quickly to be a fresh tap: maybe the key was already lying on "
			"the phone. Take the YubiKey away, then hold it to the phone again (slot %1).").arg(slot), true);
}

void SignetDeviceManager::keyBuilderFinished(int status)
{
	QObject *login = loginComponent();
	callQml(login, "hideTouchPrompt");
	if (status != HwKey::STATUS_OK) {
		// NFC was switched off, or the phone has none: the unlock screen
		// shows its NFC card for these.
		QString kind = status == HwKey::STATUS_NFC_OFF ? "nfc" : status == HwKey::STATUS_NO_NFC ? "nonfc" : "";
		if (m_ui && !kind.isEmpty()) {
			m_ui->refresh();
		}
		callQml(login, "loginFailed", HwKey::statusMessage((HwKey::Status)status, m_hwKeySlot), kind);
		return;
	}
	QByteArray key = m_keyBuilder->takeKey();
	if (m_deviceState != SignetApplication::STATE_LOGGED_OUT || key.isEmpty()) {
		HwKey::wipe(key);
		callQml(login, "loginFailed", HwKey::statusMessage(HwKey::STATUS_ERROR));
		return;
	}
	callQml(login, "setBusy", true, QString("Waiting for the Signet\u2026"));
	callQml(login, "showButtonPrompt");
	m_lockWhenUnlocked = false;
	m_buttonCanceled = false;
	::signetdev_login(nullptr, &m_signetdevCmdToken, (u8 *)key.data(), (unsigned int)key.length(), 0);
	HwKey::wipe(key);
}

void SignetDeviceManager::lockSignal()
{
	m_idleTimer.stop();
	PhoneSecurity::clearClipboard();
	m_lockReason = LOCK_BUTTON;
	if (m_copyUid != -1 && m_signetdevCmdToken != -1) {
		// Still waiting for the button to copy a password: stop that first.
		m_copyUid = -1;
		::signetdev_cancel_button_wait();
	}
	::signetdev_logout(nullptr, &m_signetdevCmdToken);
}

void SignetDeviceManager::copyUsernameSignal(int uid)
{
	account *a = findAccount(uid);
	if (!a) {
		return;
	}
	QString user = a->userName.isEmpty() ? a->email : a->userName;
	if (user.isEmpty()) {
		return;
	}
	// Like the desktop app: cleared again after 30 seconds.
	PhoneSecurity::copySecret(user);
	callQml(unlockedItem(), "usernameCopied", uid, a->getTitle());
}

void SignetDeviceManager::copyPasswordSignal(int uid)
{
	account *a = findAccount(uid);
	if (!a || m_signetdevCmdToken != -1) {
		// Another command (another copy) is still running.
		return;
	}
	m_copyUid = uid;
	m_buttonCanceled = false;
	callQml(unlockedItem(), "showButtonPrompt", uid, a->getTitle());
	::signetdev_read_uid(nullptr, &m_signetdevCmdToken, a->id, 0);
}

void SignetDeviceManager::clearClipboardSignal()
{
	PhoneSecurity::clearClipboard();
}

void SignetDeviceManager::enterDeviceState(int state)
{
	if (m_deviceState == SignetApplication::STATE_LOGGED_IN &&
	    state != SignetApplication::STATE_LOGGED_IN) {
		m_idleTimer.stop();
		PhoneSecurity::clearClipboard();
		clearEntries();
	}
	m_deviceState = (SignetApplication::device_state)(state);
	g_unlocked.storeRelease(m_deviceState == SignetApplication::STATE_LOGGED_IN ||
				m_deviceState == SignetApplication::STATE_LOGGED_IN_LOADING_ACCOUNTS ? 1 : 0);

	switch (m_deviceState) {
	case SignetApplication::STATE_CONNECTING: {
		clearEntries();
		m_connectingTimer.setSingleShot(true);
		m_connectingTimer.setInterval(1000);
		m_connectingTimer.start();
		setLoaderSource("connecting.qml");
	}
	break;
	case SignetApplication::STATE_LOGGED_OUT: {
		setLoaderSource("login.qml");
	} break;
	case SignetApplication::STATE_LOGGED_IN_LOADING_ACCOUNTS: {
		clearEntries();
		setLoaderSource("loading_entries.qml");
	}
	break;
	case SignetApplication::STATE_LOGGED_IN: {
		m_sinceLastUse.restart();
		m_idleTimer.start();
		setLoaderSource("unlocked.qml");
	}
	break;
	case SignetApplication::STATE_UNINITIALIZED: {
		setLoaderSource("uninitialized.qml");
	}
	break;
	default:
		break;
	}
}

void SignetDeviceManager::signetdevStartupResp(signetdevCmdRespInfo info, signetdev_startup_resp_data resp)
{
	if (info.token != m_signetdevCmdToken) {
		return;
	}
	m_signetdevCmdToken = -1;
	int code = info.resp_code;
	SignetApplication *app = SignetApplication::get();
	QByteArray salt;
	int keyLength = LOGIN_KEY_SZ;
	int saltLength = SALT_SZ_V1;
	int root_block_format = resp.root_block_format;
	int device_state = resp.device_state;
	int db_format = resp.db_format;
	if (root_block_format >= 2) {
		saltLength = SALT_SZ_V2;
	}
	salt = QByteArray((const char *)resp.salt, saltLength);
	app->setSaltLength(saltLength);
	app->setSalt(salt);
	app->setHashfn(QByteArray((const char *)resp.hashfn, HASH_FN_SZ));
	app->setKeyLength(keyLength);
	app->setDBFormat(db_format);
	app->setConnectedFirmwareVersion(resp.fw_major_version, resp.fw_minor_version, resp.fw_step_version);

	switch (code) {
	case UNKNOWN_DB_FORMAT:
		enterDeviceState(SignetApplication::STATE_UNINITIALIZED);
		break;
	case OKAY:
		switch (device_state) {
		case DS_LOGGED_OUT:
			enterDeviceState(SignetApplication::STATE_LOGGED_OUT);
			break;
		case DS_LOGGED_IN:
			// Left unlocked (for example by the app being closed): lock it,
			// so this app always asks for the password and YubiKey.
			::signetdev_logout(nullptr, &m_signetdevCmdToken);
			break;
		case DS_UNINITIALIZED:
			enterDeviceState(SignetApplication::STATE_UNINITIALIZED);
			break;
		}
		break;
	case BUTTON_PRESS_CANCELED:
	case BUTTON_PRESS_TIMEOUT:
	case SIGNET_ERROR_DISCONNECT:
	case SIGNET_ERROR_QUIT:
		return;
	default:
		emit abort();
		return;
	}
}

void SignetDeviceManager::signetdevCmdResp(signetdevCmdRespInfo info)
{
	if (info.token != m_signetdevCmdToken) {
		return;
	}
	m_signetdevCmdToken = -1;
	int code = info.resp_code;

	switch (code) {
	case OKAY:
	case BUTTON_PRESS_CANCELED:
	case BUTTON_PRESS_TIMEOUT:
	case BAD_PASSWORD:
	case SIGNET_ERROR_DISCONNECT:
	case SIGNET_ERROR_QUIT:
		break;
	default:
		emit abort();
		return;
	}
	switch (info.cmd) {
	case SIGNETDEV_CMD_LOGIN:
		if (code == BAD_PASSWORD) {
			// The Signet can't tell which part was wrong.
			callQml(loginComponent(), "loginFailed", m_hwKeyRequired ?
				QString("Incorrect password, or not the right YubiKey or recovery secret.") :
				QString("Incorrect password, try again."));
		} else if (code == OKAY && m_lockWhenUnlocked) {
			m_lockWhenUnlocked = false;
			callQml(loginComponent(), "loginFailed",
				QString("The phone was locked, so the Signet was locked again. Unlock it again."));
			::signetdev_logout(nullptr, &m_signetdevCmdToken);
		} else if (code == OKAY) {
			enterDeviceState(SignetApplication::STATE_LOGGED_IN_LOADING_ACCOUNTS);
		} else if (code == BUTTON_PRESS_CANCELED && m_buttonCanceled) {
			callQml(loginComponent(), "loginFailed", QString("Canceled. The Signet is still locked."));
		} else if (code == BUTTON_PRESS_CANCELED || code == BUTTON_PRESS_TIMEOUT) {
			callQml(loginComponent(), "loginFailed",
				QString("The Signet\u2019s button wasn\u2019t pressed in time. Try again."));
		}
		m_buttonCanceled = false;
		break;
	case SIGNETDEV_CMD_LOGOUT:
		if (code == OKAY) {
			enterDeviceState(SignetApplication::STATE_LOGGED_OUT);
		}
		break;
	default:
		break;
	}
}

void SignetDeviceManager::signetdevEventAsync(int eventType)
{
	Q_UNUSED(eventType);
}

void SignetDeviceManager::signetdevEvent(int eventType)
{
	Q_UNUSED(eventType);
}

void SignetDeviceManager::signetdevReadAllUIdsResp(signetdevCmdRespInfo info, int id, QByteArray data, QByteArray mask)
{
	if (info.token != m_signetdevCmdToken) {
		return;
	}
	if (info.resp_code == OKAY && id >= MIN_UID && id <= MAX_UID) {
		block b;
		b.data = data;
		b.mask = mask;
		esdbEntry_1 tmp(id);
		tmp.fromBlock(&b);
		m_entriesLoaded++;
		if (b.readError) {
			// Too short to hold its own header: damaged.
			m_entriesUnreadable++;
		} else if (tmp.type == ESDB_TYPE_ACCOUNT) {
			esdbEntry *entry = m_acctTypeModule.decodeEntry(id, tmp.revision, nullptr, &b);
			if (entry && !b.readError) {
				m_entries.push_back(entry);
			} else {
				delete entry;
				m_entriesUnreadable++;
			}
		}
		if (m_loadingProgress) {
			m_loadingProgress->setProperty("from", QVariant(0));
			m_loadingProgress->setProperty("to", QVariant(info.messages_remaining + m_entriesLoaded));
			m_loadingProgress->setProperty("value", QVariant(m_entriesLoaded));
		}
	}
	if (!info.messages_remaining) {
		m_signetdevCmdToken = -1;
		showEntries();
		enterDeviceState(SignetApplication::STATE_LOGGED_IN);
	}
}

void SignetDeviceManager::signetdevReadUIdResp(signetdevCmdRespInfo info, QByteArray data, QByteArray mask)
{
	if (info.token != m_signetdevCmdToken) {
		return;
	}
	m_signetdevCmdToken = -1;
	int uid = m_copyUid;
	m_copyUid = -1;
	bool canceled = m_buttonCanceled;
	m_buttonCanceled = false;
	QObject *unlocked = unlockedItem();
	if (info.resp_code != OKAY) {
		HwKey::wipe(data);
		if (canceled && info.resp_code == BUTTON_PRESS_CANCELED) {
			callQml(unlocked, "hideButtonPrompt");
		} else if (info.resp_code == BUTTON_PRESS_CANCELED || info.resp_code == BUTTON_PRESS_TIMEOUT) {
			account *a = findAccount(uid);
			callQml(unlocked, "notPressed", uid, a ? a->getTitle() : QString());
		} else {
			callQml(unlocked, "hideButtonPrompt");
			callQml(unlocked, "showNote", QString("The Signet couldn\u2019t read that account, so nothing was copied."), true);
		}
		return;
	}
	block b;
	b.data = data;
	b.mask = mask;
	esdbEntry_1 tmp(-1);
	tmp.fromBlock(&b);
	esdbEntry *entry = nullptr;
	if (!b.readError && tmp.type == ESDB_TYPE_ACCOUNT) {
		entry = m_acctTypeModule.decodeEntry(-1, tmp.revision, nullptr, &b);
	}
	if (entry && !b.readError) {
		account *a = (account *)entry;
		PhoneSecurity::copySecret(a->password);
		callQml(unlocked, "passwordCopied", uid, PhoneSecurity::clipboardClearSeconds);
	} else {
		callQml(unlocked, "hideButtonPrompt");
		callQml(unlocked, "showNote", QString("That account couldn\u2019t be read, so nothing was copied."), true);
	}
	if (entry) {
		// Don't leave the password in memory.
		entry->clearSecrets();
		delete entry;
	}
	HwKey::wipe(data);
	HwKey::wipe(b.data);
}

#include "signetdevicemanager.h"
#include "signetapplication.h"
#include "esdbgroupmodel.h"
#include "phonesecurity.h"
#include "hwkey/loginkey.h"
#include "hwkey/loginkeybuilder.h"


#include <QAbstractListModel>
#include <QEvent>
#include <QGuiApplication>
#include <QQmlContext>
#include <QStringLiteral>
#include <QList>
#include <QStringList>

#include <algorithm>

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
		enterDeviceState(SignetApplication::STATE_LOGGED_OUT);
	} else if (m_deviceState == SignetApplication::STATE_LOGGED_OUT && m_signetdevCmdToken != -1) {
		// A login is waiting for the Signet's button.
		m_lockWhenUnlocked = true;
	}
}

class EsdbEntryModel : public QAbstractListModel
{
	QList<esdbEntry *> *m_entries;
public:
	EsdbEntryModel(QList<esdbEntry *> *entries);
	QVariant data(const QModelIndex &index, int role) const override;
	int rowCount(const QModelIndex &parent) const override;
};

EsdbEntryModel::EsdbEntryModel(QList<esdbEntry *> *entries) :
	m_entries(entries)
{
}

QVariant EsdbEntryModel::data(const QModelIndex &index, int role) const
{
	if (role == Qt::DisplayRole) {
		if (index.row() >= 0 && index.row() < m_entries->size()) {
			return m_entries->at(index.row())->getTitle();
		}
	}
	return QVariant();
}

int EsdbEntryModel::rowCount(const QModelIndex &parent) const
{
	Q_UNUSED(parent);
	return m_entries->length();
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
	m_loadingProgress(nullptr),
	m_entriesLoaded(0),
	m_entriesUnreadable(0)
{
	SignetApplication *app = SignetApplication::get();

	m_model = new EsdbEntryModel(&m_entriesFiltered);
	m_groupModel = new EsdbGroupModel(&m_groupsSorted);

	connect(m_keyBuilder, SIGNAL(touchNeeded(int)), this, SLOT(keyBuilderTouchNeeded(int)));
	connect(m_keyBuilder, SIGNAL(touchAgain(int)), this, SLOT(keyBuilderTouchAgain(int)));
	connect(m_keyBuilder, SIGNAL(finished(int)), this, SLOT(keyBuilderFinished(int)));

	QObject *mainLoader = findQMLObject("mainLoader");
	connect(mainLoader, SIGNAL(loaded()), this, SLOT(loaded()));
	app->setAsyncListener(this);

	connect(app, SIGNAL(deviceOpened(enum signetdev_device_type)), this, SLOT(deviceOpened()));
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
	}
}

void SignetDeviceManager::applicationStateChanged(Qt::ApplicationState state)
{
	if (state == Qt::ApplicationActive && m_deviceState == SignetApplication::STATE_LOGGED_IN &&
	    m_sinceLastUse.elapsed() >= IDLE_LOCK_MS) {
		lockSignal();
	}
}

void SignetDeviceManager::connectingTimer()
{
	setLoaderSource("no_device.qml");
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

// The QML functions called from here all take two arguments.
void SignetDeviceManager::callQml(QObject *obj, const char *function, const QVariant &a, const QVariant &b)
{
	if (obj) {
		QMetaObject::invokeMethod(obj, function, Q_ARG(QVariant, a), Q_ARG(QVariant, b));
	}
}

void SignetDeviceManager::clearEntries()
{
	m_groups.clear();
	m_groupsSorted.clear();
	m_entriesFiltered.clear();
	m_model->layoutChanged();
	m_groupModel->layoutChanged();
	for (auto e : m_entries) {
		e->clearSecrets();
		delete e;
	}
	m_entries.clear();
}

void SignetDeviceManager::filterEntries(QString groupName, QString search)
{
	m_entriesFiltered.clear();
	for (auto e : m_entries) {
		if (e->getPath() == groupName && e->getTitle().contains(search, Qt::CaseInsensitive)) {
			m_entriesFiltered.push_back(e);
		}
	}
	std::sort(m_entriesFiltered.begin(), m_entriesFiltered.end(), [](esdbEntry *i, esdbEntry *j) {
		return QString::compare(i->getTitle(), j->getTitle(), Qt::CaseInsensitive) < 0;
	});
	m_model->layoutChanged();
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
	QString note;
	if (m_hwKeyRequired) {
		note = QString("This Signet also needs your YubiKey%1. After you tap Unlock, hold it "
			       "against the back of the phone (NFC). Keep the Signet plugged in.")
		       .arg(m_hwKeySlot ? QString(" (slot %1)").arg(m_hwKeySlot) : QString());
	}
	callQml(loginComponent(), "setHardwareKey", m_hwKeyRequired, note);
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
			updateHardwareKeyInfo();
		}
		} break;
	case SignetApplication::STATE_LOGGED_IN_LOADING_ACCOUNTS: {
		m_loadingProgress = loader->findChild<QObject *>("loadingProgress");
		m_entriesLoaded = 0;
		m_entriesUnreadable = 0;
		::signetdev_read_all_uids(nullptr, &m_signetdevCmdToken, 1);
		} break;
	case SignetApplication::STATE_LOGGED_IN: {
		QObject *unlockedItem = loader->findChild<QObject *>("unlockedItem");
		if (unlockedItem) {
			connect(unlockedItem, SIGNAL(lockSignal()), this, SLOT(lockSignal()));
			connect(unlockedItem, SIGNAL(filterTextChangedSignal(QString)), this, SLOT(filterTextChangedSignal(QString)));
			connect(unlockedItem, SIGNAL(filterGroupChangedSignal(int)), this, SLOT(filterGroupChangedSignal(int)));
			connect(unlockedItem, SIGNAL(copyUsernameSignal(int)), this, SLOT(copyUsernameSignal(int)));
			connect(unlockedItem, SIGNAL(copyPasswordSignal(int)), this, SLOT(copyPasswordSignal(int)));
			if (m_entriesUnreadable) {
				callQml(unlockedItem, "showNote",
					QString("%1 entries couldn't be read and are not shown. They were left "
						"untouched on the Signet.").arg(m_entriesUnreadable));
			}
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

void SignetDeviceManager::keyBuilderTouchNeeded(int slot)
{
	callQml(loginComponent(), "showTouchPrompt",
		QString("Hold your YubiKey flat against the back of the phone now (slot %1), near the NFC "
			"reader, until this message closes.\n\nIf it is plugged in over USB instead, touch "
			"it when it blinks.\n\nThe app stops waiting after about 30 seconds.").arg(slot));
}

void SignetDeviceManager::keyBuilderTouchAgain(int slot)
{
	callQml(loginComponent(), "showTouchPrompt",
		QString("That answer came back too quickly to be a fresh tap. Maybe the key was already "
			"lying on the phone.\n\nTake the YubiKey away from the phone, then hold it there "
			"again (slot %1).").arg(slot));
}

void SignetDeviceManager::keyBuilderFinished(int status)
{
	QObject *login = loginComponent();
	callQml(login, "hideTouchPrompt");
	if (status != HwKey::STATUS_OK) {
		callQml(login, "loginFailed", HwKey::statusMessage((HwKey::Status)status, m_hwKeySlot));
		return;
	}
	QByteArray key = m_keyBuilder->takeKey();
	if (m_deviceState != SignetApplication::STATE_LOGGED_OUT || key.isEmpty()) {
		HwKey::wipe(key);
		callQml(login, "loginFailed", HwKey::statusMessage(HwKey::STATUS_ERROR));
		return;
	}
	callQml(login, "setBusy", true, QString("Press the button on your Signet."));
	m_lockWhenUnlocked = false;
	::signetdev_login(nullptr, &m_signetdevCmdToken, (u8 *)key.data(), (unsigned int)key.length(), 0);
	HwKey::wipe(key);
}

void SignetDeviceManager::lockSignal()
{
	m_idleTimer.stop();
	PhoneSecurity::clearClipboard();
	::signetdev_logout(nullptr, &m_signetdevCmdToken);
}

void SignetDeviceManager::filterTextChangedSignal(QString text)
{
	m_filterEntry = text;
	filterEntries(m_filterGroup, m_filterEntry);
}

void SignetDeviceManager::filterGroupChangedSignal(int index)
{
	if (index < 0 || index >= m_groupsSorted.size()) {
		m_filterGroup = QString();
	} else {
		m_filterGroup = m_groupsSorted.at(index);
	}
	if (m_filterGroup == QString("Unsorted")) {
		m_filterGroup = QString();
	}
	filterEntries(m_filterGroup, m_filterEntry);
}

void SignetDeviceManager::copyUsernameSignal(int index)
{
	if (index >= 0 && index < m_entriesFiltered.size()) {
		account *a = (account *)m_entriesFiltered.at(index);
		// Like the desktop app: cleared again after 30 seconds.
		PhoneSecurity::copySecret(a->userName);
		QObject *loader = findQMLObject("mainLoader");
		callQml(loader ? loader->findChild<QObject *>("unlockedItem") : nullptr, "showNote",
			QString("Username copied. It will be cleared from the clipboard in %1 seconds.")
			.arg(PhoneSecurity::clipboardClearSeconds));
	}
}

void SignetDeviceManager::copyPasswordSignal(int index)
{
	if (index >= 0 && index < m_entriesFiltered.size()) {
		account *a = (account *)m_entriesFiltered.at(index);
		::signetdev_read_uid(nullptr, &m_signetdevCmdToken, a->id, 0);
	}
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
		m_qmlEngine.rootContext()->setContextProperty("entryModel", m_model);
		m_qmlEngine.rootContext()->setContextProperty("groupModel", m_groupModel);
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
		} else if (code == BUTTON_PRESS_CANCELED || code == BUTTON_PRESS_TIMEOUT) {
			callQml(loginComponent(), "loginFailed",
				QString("The Signet's button wasn't pressed. Try again."));
		}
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
				QString group = entry->getPath();
				if (!group.size()) {
					group = "Unsorted";
				}
				if (!m_groups.contains(group)) {
					m_groups.insert(group);
					m_groupsSorted.append(group);
				}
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
		std::sort(m_groupsSorted.begin(), m_groupsSorted.end(), [](const QString &i, const QString &j) {
			return QString::compare(i, j, Qt::CaseInsensitive) < 0;
		});
		m_groupModel->layoutChanged();
		m_filterGroup = QString();
		m_filterEntry = QString();
		enterDeviceState(SignetApplication::STATE_LOGGED_IN);
		filterEntries(QString(), QString());
	}
}

void SignetDeviceManager::signetdevReadUIdResp(signetdevCmdRespInfo info, QByteArray data, QByteArray mask)
{
	if (info.token != m_signetdevCmdToken) {
		return;
	}
	m_signetdevCmdToken = -1;
	QObject *loader = findQMLObject("mainLoader");
	QObject *unlockedItem = loader ? loader->findChild<QObject *>("unlockedItem") : nullptr;
	if (info.resp_code != OKAY) {
		if (info.resp_code == BUTTON_PRESS_CANCELED || info.resp_code == BUTTON_PRESS_TIMEOUT) {
			callQml(unlockedItem, "showNote", QString("The Signet's button wasn't pressed, so nothing was copied."));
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
		callQml(unlockedItem, "showNote",
			QString("Password copied. It will be cleared from the clipboard in %1 seconds.")
			.arg(PhoneSecurity::clipboardClearSeconds));
	} else {
		callQml(unlockedItem, "showNote", QString("That entry couldn't be read, so nothing was copied."));
	}
	if (entry) {
		// Don't leave the password in memory.
		entry->clearSecrets();
		delete entry;
	}
	HwKey::wipe(data);
	HwKey::wipe(b.data);
}

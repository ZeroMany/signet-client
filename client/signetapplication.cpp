#include "signetapplication.h"
#include "hwkey/loginkey.h"

#ifndef Q_OS_ANDROID
#include "desktop/mainwindow.h"
#include "desktop/theme.h"
#include "desktop/messageboxstyle.h"
#else
#include "android/signetdevicemanager.h"
#endif

#include <QMenu>
#include <QScreen>
#include <QApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStyleFactory>

extern "C" {
#include "signetdev/host/signetdev.h"
#include "crypto_scrypt.h"
};

#ifndef Q_OS_ANDROID
#include "systemtray.h"
#ifdef Q_OS_UNIX
#include "desktop/unixsignalwatcher.h"
#include "desktop/safeactions.h"
#include <signal.h>
#endif
#endif


#define DEFAULT_SCRYPT_N_VALUE_LOG2 12
#define DEFAULT_SCRYPT_N_VALUE (1<<DEFAULT_SCRYPT_N_VALUE_LOG2)
#define DEFAULT_SCRYPT_R_VALUE 32
#define DEFAULT_SCRIPT_P_VALUE 1

SignetApplication *SignetApplication::g_singleton = nullptr;

void SignetApplication::deviceOpenedS(enum signetdev_device_type dev_type, void *this_)
{
	((SignetApplication *)this_)->deviceOpened(dev_type);
}

void SignetApplication::deviceClosedS(void *this_)
{
	((SignetApplication *)this_)->deviceClosed();
}

void SignetApplication::connectionErrorS(void *this_)
{
	((SignetApplication *)this_)->connectionError();
}

SignetApplication::SignetApplication(int &argc, char **argv) :
#ifdef Q_OS_ANDROID
	QApplication(argc, argv),
#else
	// Finds an open copy of the app. It stays the same across the change of
	// name, so Signet Vibe and an older Signet are never open together.
	QtSingleApplication("signetdev-1209-df11", argc, argv),
#endif
	m_signetAsyncListener(nullptr),
	m_bootMode(HC_BOOT_UNKNOWN_MODE)
{
#ifndef Q_OS_ANDROID
	m_main_window = nullptr;
#endif

#ifndef Q_OS_ANDROID
	QRect desktopRect = QGuiApplication::primaryScreen()->geometry();
	int desktopHeight = desktopRect.height();
	int toolIconPx;
	int fontPx;
	int fontLargePx;
	int viewIconPx;
	int marginPx;
	int paddingPx;

	if (desktopHeight >= 1600) {
		viewIconPx = 32;
		toolIconPx = 32;
		marginPx = 3;
		paddingPx = 3;
#ifdef Q_OS_LINUX
		fontPx = 24;
		fontLargePx = 26;
#elif defined(Q_OS_WINDOWS)
		fontPx = 18;
		fontLargePx = 22;
#elif defined(Q_OS_MACOS)
		fontPx = 18;
		fontLargePx = 22;
#else
		fontPx = 18;
		fontLargePx = 22;
#endif
	} else if (desktopHeight > 1000) {
		viewIconPx = 22;
		toolIconPx = 22;
		marginPx = 2;
		paddingPx = 2;
#ifdef Q_OS_LINUX
		fontPx = 15;
		fontLargePx = 19;
#elif defined(Q_OS_WINDOWS)
		fontPx = 13;
		fontLargePx = 16;
#elif defined(Q_OS_MACOS)
		fontPx = 13;
		fontLargePx = 16;
#else
		fontPx = 13;
		fontLargePx = 16;
#endif
	} else {
		viewIconPx = 16;
		toolIconPx = 16;
		marginPx = 2;
		paddingPx = 2;
#ifdef Q_OS_LINUX
		fontPx = 12;
		fontLargePx = 14;
#elif defined(Q_OS_WINDOWS)
		fontPx = 10;
		fontLargePx = 13;
#elif defined(Q_OS_MACOS)
		fontPx = 10;
		fontLargePx = 13;
#else
		fontPx = 10;
		fontLargePx = 13;
#endif
	}

	m_iconPixelsDefault = toolIconPx;
	m_textPixelsDefault = fontPx;
	m_largeTextPixelsDefault = fontLargePx;

	QString fontPxStr = QString::number(fontPx);
	QString fontLargePxStr = QString::number(fontLargePx);
	QString marginPxStr = QString::number(marginPx);
	QString paddingPxStr = QString::number(paddingPx);

	setStyle(QStyleFactory::create("Fusion"));
	Theme::apply(this,
			"QPushButton { font-size: " + fontPxStr + "px; qproperty-iconSize: " + QString::number(toolIconPx) + "px}\n"
			"QAbstractItemView { font-size: " + fontPxStr + "px; qproperty-iconSize: " + QString::number(viewIconPx) + "px}\n"
			"genericText {font-size: " + fontPxStr + "px}\n"
			"processingText {font-size: " + fontPxStr + "px; Font: italic bold}\n"
			"noteText { font-size: " + fontPxStr + "px; Font: italic}\n"
			"errorText { font-size: " + fontPxStr + "px }\n"
			"emphasisText { font-size: " + fontPxStr + "px; Font: bold }\n"
			"emphasisLargeText { font-size: " + fontLargePxStr + "px; Font: bold }\n"
			"QProgressBar {font-size: " + fontPxStr + "px}\n"
			"QCheckBox {font-size: " + fontPxStr + "px}\n"
			"QWindow {font-size: " + fontPxStr + "px}\n"
			"QRadioButton {font-size: " + fontPxStr + "px}\n"
			"QComboBox {font-size: " + fontPxStr + "px; padding:" + paddingPxStr +"}\n"
			"QTextEdit {font-size: " + fontPxStr + "px; padding:" + paddingPxStr + "}\n"
			"QLineEdit {font-size: " + fontPxStr + "px; padding:" + paddingPxStr + "}\n"
			"QSpinBox {font-size: " + fontPxStr + "px; padding:"+ paddingPxStr + "}\n"
			"QLabel {font-size: " + fontPxStr + "px; margin: "+ marginPxStr +"px}\n");
	MessageBoxStyle::install(this);
#endif
	g_singleton = this;
#ifndef Q_OS_ANDROID
	m_systray = new SystemTray();
#endif
	qRegisterMetaType<signetdevCmdRespInfo>();
	qRegisterMetaType<signetdev_startup_resp_data>();
	qRegisterMetaType<signetdev_get_progress_resp_data>();
	qRegisterMetaType<cleartext_pass>();
	qRegisterMetaType<QVector<int> >("QVector<int>");
	qRegisterMetaType<enum signetdev_device_type>();
}

void SignetApplication::generateScryptKey(const QString &password, QByteArray &key, const QByteArray &salt, unsigned int N, unsigned int r, unsigned int s)
{
	QByteArray password_utf8 = password.toUtf8();
	if (crypto_scrypt((u8 *)password_utf8.data(), password_utf8.size(),
		      (u8 *)salt.data(), salt.size(),
		      N, r, s,
		      (u8 *)key.data(), key.size()) != 0) {
		key.clear();
	}
	password_utf8.fill(0);

}


void SignetApplication::getFirmwareVersion(int &major, int &minor, int &step)
{
	switch (m_deviceType) {
	case SIGNETDEV_DEVICE_HC:
		major = 0;
		minor = 2;
		step = 0;
		break;
	case SIGNETDEV_DEVICE_ORIGINAL:
		major = 1;
		minor = 3;
		step = 4;
		break;
	default:
		major = 0;
		minor = 0;
		step = 0;
		break;
	}
}

void SignetApplication::generateKey(const QString &password, QByteArray &key, const QByteArray &hashfn, const QByteArray &salt, int keyLength)
{
	// A Signet that needs a YubiKey must never be sent a password-only
	// key. Those logins go through HwKey::LoginKeyBuilder instead.
	if (!hashfn.isEmpty() && (unsigned char)hashfn.at(0) == HwKey::HASHFN_SCRYPT_YUBIKEY) {
		HwKey::wipe(key);
		return;
	}
	HwKey::passwordKey(password, hashfn, salt, keyLength, key);
}

void SignetApplication::deviceEventS(void *cb_param, int event_type, const void *data, int data_len)
{
	Q_UNUSED(data_len);
	SignetApplication *this_ = (SignetApplication *)cb_param;;
	switch(event_type) {
	case 1:
		if (this_->m_signetAsyncListener) {
			this_->m_signetAsyncListener->signetdevEventAsync(event_type);
		}
		this_->signetdevEvent(event_type);
		break;
	case 2:
		this_->signetdevTimerEvent(((u8 *)data)[0]);
		break;
	}
}

void SignetApplication::setAsyncListener(SignetAsyncListener *l)
{
	m_signetAsyncListener = l;
}

void SignetApplication::commandRespS(void *cb_param, void *cmd_user_param, int cmd_token, int cmd, int end_device_state, int messages_remaining, int resp_code, const void *resp_data)
{
	signetdevCmdRespInfo info;
	info.param = cmd_user_param;
	info.cmd = cmd;
	info.token = cmd_token;
	info.resp_code = resp_code;
	info.end_device_state = end_device_state;
	info.messages_remaining = messages_remaining;

	SignetApplication *this_ = static_cast<SignetApplication *>(cb_param);
	switch(cmd) {
	case SIGNETDEV_CMD_READ_ALL_UIDS: {
		if (resp_data && resp_code == OKAY) {
			signetdev_read_all_uids_resp_data *resp = (signetdev_read_all_uids_resp_data *)resp_data;
			int size = qBound(0, resp->size, MAX_CMD_PACKET_PAYLOAD_SIZE);
			QByteArray data((char *)resp->data, size);
			QByteArray mask((char *)resp->mask, size);
			this_->signetdevReadAllUIdsResp(info, resp->uid, data, mask);
		} else {
			QByteArray data;
			QByteArray mask;
			this_->signetdevReadAllUIdsResp(info, -1, data, mask);
		}
	}
	break;
	case SIGNETDEV_CMD_GET_RAND_BITS: {
		signetdev_get_rand_bits_resp_data *resp = (signetdev_get_rand_bits_resp_data *)resp_data;
		QByteArray data;
		if (resp) {
			data = QByteArray((const char *)resp->data, qBound(0, resp->size, MAX_CMD_PACKET_PAYLOAD_SIZE));
		}
		this_->signetdevGetRandBits(info, data);
	}
	break;
	case SIGNETDEV_CMD_READ_BLOCK: {
		QByteArray blk((const char *)resp_data, ::signetdev_device_block_size());
		this_->signetdevReadBlockResp(info, blk);
	}
	break;
	case SIGNETDEV_CMD_GET_PROGRESS: {
		signetdev_get_progress_resp_data *resp = (signetdev_get_progress_resp_data *)resp_data;
		this_->signetdevGetProgressResp(info, *resp);
	}
	break;
	case SIGNETDEV_CMD_STARTUP: {
		QByteArray hashfn;
		QByteArray salt;
		signetdev_startup_resp_data resp;
		if (resp_data && (resp_code == OKAY || resp_code == UNKNOWN_DB_FORMAT)) {
			signetdev_startup_resp_data *resp_ = (signetdev_startup_resp_data *)resp_data;
			resp = *resp_;
		}
		this_->signetdevStartupResp(info, resp);
	}
	break;
	case SIGNETDEV_CMD_READ_UID: {
		if (resp_data && resp_code == OKAY) {
			signetdev_read_uid_resp_data *resp = (signetdev_read_uid_resp_data *)resp_data;
			int size = qBound(0, resp->size, MAX_CMD_PACKET_PAYLOAD_SIZE);
			QByteArray data((char *)resp->data, size);
			QByteArray mask((char *)resp->mask, size);
			this_->signetdevReadUIdResp(info, data, mask);
		} else {
			QByteArray data;
			QByteArray mask;
			this_->signetdevReadUIdResp(info, data, mask);
		}
	}
	break;
	case SIGNETDEV_CMD_READ_CLEARTEXT_PASSWORD_NAMES: {
		QStringList l;
		QVector<int> f;
		if (resp_data && resp_code == OKAY) {
			for (int i = 0; i < NUM_CLEARTEXT_PASS; i++) {
				const u8 *data = ((const u8 *)resp_data) + i * (CLEARTEXT_PASS_NAME_SIZE + 1);
				u8 format = data[0];
				f.append(format);
				QString s = QString::fromUtf8(((const char *)data) + 1);
				l.push_back(s);
			}
		}
		this_->signetdevReadCleartextPasswordNames(info, f, l);
	}
	break;
	case SIGNETDEV_CMD_READ_CLEARTEXT_PASSWORD: {
		cleartext_pass resp;
		if (resp_code == OKAY && resp_data) {
			cleartext_pass *resp_ = (cleartext_pass *)resp_data;
			resp = *resp_;
		}
		this_->signetdevReadCleartextPassword(info, resp);
	}
	break;
	default:
		this_->signetdevCmdResp(info);
		break;
	}
}

#if defined(Q_OS_UNIX) && !defined(Q_OS_ANDROID)
void SignetApplication::quitSignalReceived(int sig)
{
	if (m_main_window) {
		m_main_window->quit();
		return;
	}
	// The main window is still being set up, so nothing is unlocked yet.
	// Clear the clipboard and stop the usual way for this signal.
	SafeActions::clearClipboard();
	::signal(sig, SIG_DFL);
	::raise(sig);
}
#endif

void SignetApplication::init(bool startInTray)
{
	signetdev_initialize_api();
	signetdev_set_device_opened_cb(deviceOpenedS, this);
	signetdev_set_device_closed_cb(deviceClosedS, this);
	signetdev_set_command_resp_cb(commandRespS, this);
	signetdev_set_device_event_cb(deviceEventS, this);
	signetdev_set_error_handler(connectionErrorS, this);

#ifndef Q_OS_ANDROID
#ifdef Q_OS_UNIX
	// Ctrl+C, "kill" or closing the terminal quits the same way as the
	// Quit menu item, so the device is locked and the clipboard cleared
	// first. Set up before the main window, which can show set-up
	// questions while it is being built.
	UnixSignalWatcher *signalWatcher = new UnixSignalWatcher(this);
	QObject::connect(signalWatcher, SIGNAL(quitRequested(int)), this, SLOT(quitSignalReceived(int)));
#endif
	m_main_window = new MainWindow();

	connect(this, SIGNAL(connectionError()), m_main_window, SLOT(connectionError()));

	QObject::connect(this, SIGNAL(messageReceived(QString)), m_main_window, SLOT(messageReceived(QString)));
	QObject::connect(m_systray, SIGNAL(activated(QSystemTrayIcon::ActivationReason)),
			 this, SLOT(trayActivated(QSystemTrayIcon::ActivationReason)));
	QObject::connect(this, SIGNAL(signetdevEvent(int)), m_main_window, SLOT(signetDevEvent(int)));

	m_main_window->setWindowTitle("Signet Vibe");
	QIcon app_icon = Theme::appIcon();
	m_main_window->setWindowIcon(app_icon);
	m_systray->setIcon(app_icon);
	m_systray->show();
	if (!startInTray) {
		m_main_window->show();
	}
#else
	m_signetDeviceManager = new SignetDeviceManager(m_qmlEngine, this);
	Q_UNUSED(startInTray);
#endif
}


QMessageBox *SignetApplication::messageBoxError(QMessageBox::Icon icon, const QString &title, const QString &text, QWidget *parent)
{
	QMessageBox *box = new QMessageBox(icon, title, text, QMessageBox::Ok, parent);
	box->setWindowModality(Qt::WindowModal);
	box->setAttribute(Qt::WA_DeleteOnClose);
	box->show();
	return box;
}

QMessageBox *SignetApplication::messageBox(QMessageBox::Icon icon, const QString &title, const QString &headline,
					       const QString &detail, QWidget *parent)
{
	QMessageBox *box = new QMessageBox(icon, title, headline, QMessageBox::Ok, parent);
	if (!detail.isEmpty()) {
		box->setInformativeText(detail);
	}
	box->setWindowModality(Qt::WindowModal);
	box->setAttribute(Qt::WA_DeleteOnClose);
	box->show();
	return box;
}

QMessageBox *SignetApplication::messageBoxWarn(const QString &title, const QString &text, QWidget *parent)
{
	QMessageBox *box = new QMessageBox(QMessageBox::Warning, title, text, QMessageBox::Ok, parent);
	box->setWindowModality(Qt::WindowModal);
	box->setAttribute(Qt::WA_DeleteOnClose);
	box->show();
	return box;
}


SignetApplication::~SignetApplication()
{
#ifndef Q_OS_ANDROID
	if (m_systray)
		delete m_systray;
#endif
}

#ifndef Q_OS_ANDROID
void SignetApplication::trayActivated(QSystemTrayIcon::ActivationReason reason)
{
	bool is_active = m_main_window->isActiveWindow();
	switch(reason) {
	case QSystemTrayIcon::Context: {
		QMenu *popup = new QMenu();
		QAction *open_action = popup->addAction("&Open Signet Vibe");
		QAction *quit_action = popup->addAction("Lock and e&xit");
		connect(open_action, SIGNAL(triggered(bool)), m_main_window, SLOT(open()));
		connect(quit_action, SIGNAL(triggered(bool)), m_main_window, SLOT(quit()));
		popup->exec(QCursor::pos());
		popup->deleteLater();
	}
	break;
	case QSystemTrayIcon::Trigger:
		if (!is_active) {
			m_main_window->show();
			if (m_main_window->isMinimized()) {
				m_main_window->setWindowState((m_main_window->windowState() & ~Qt::WindowMinimized) | Qt::WindowActive);
			}
			m_main_window->raise();
			m_main_window->activateWindow();
		} else {
			if (m_main_window->isMinimized()) {
				m_main_window->setWindowState((m_main_window->windowState() & ~Qt::WindowMinimized) | Qt::WindowActive);
				m_main_window->raise();
				m_main_window->activateWindow();
			} else {
				m_main_window->setWindowState((m_main_window->windowState() & ~Qt::WindowActive) | Qt::WindowMinimized);
				m_main_window->hide();
			}
		}
		break;
	default:
		break;
	}
}


#endif

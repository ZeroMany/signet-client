#include "mainwindow.h"
#include "localsettings.h"

#include <QVector>
#include <QMessageBox>
#include <QBoxLayout>
#include <QPushButton>
#include <QComboBox>
#include <QThread>
#include <QListView>
#include <QLineEdit>
#include <QAbstractButton>
#include <QPushButton>
#include <QLabel>
#include <QClipboard>
#include <QDir>
#include <QMenuBar>
#include <QBuffer>
#include <QFile>
#include <QFileDialog>
#include <QMenu>
#include <QRadioButton>
#include <QProgressBar>
#include <QStackedWidget>
#include <QJsonObject>
#include <QJsonDocument>
#include <QStandardPaths>
#include "appdirs.h"
#include "backupseal.h"
#include "sealbackups.h"
#include "unlockmemory.h"
#include "systemlockwatcher.h"
#include "challengerefresh.h"
#include "hwkey/loginkey.h"
#include <QDateTime>
#include <QDesktopServices>
#include <QJsonArray>
#include <QString>
#include <QScreen>
#include <QTextStream>
#include <zlib.h>

#include "cleartextpasswordeditor.h"

#if (QT_VERSION >= QT_VERSION_CHECK(5, 4, 0))
#endif

#include <format/KeePass2Reader.h>
#include <keys/PasswordKey.h>
#include <core/Database.h>
#include <core/Group.h>
#include <core/Entry.h>

#include "about.h"
#include "loggedinwidget.h"
#include "safeactions.h"
#include "account.h"
#include "esdbmodel.h"
#include "resetdevice.h"
#include "editaccount.h"
#include "buttonwaitdialog.h"
#include "buttonwaitwidget.h"
#include "loginwindow.h"
#include "unlockpage.h"
#include "devicepage.h"
#include "deviceconfirm.h"
#include "themebutton.h"
#include "keyboardlayouttester.h"

#include "signetapplication.h"
#include "keyboardlayouttester.h"
#include "settingspage.h"
#include "import/keepassunlockdialog.h"
#include "import/databaseimportcontroller.h"
#include "import/keepassimporter.h"

#ifdef Q_OS_UNIX
#include "import/passimporter.h"
#endif

#include "import/csvimporter.h"

extern "C" {
#include "signetdev/host/signetdev.h"
};

#include "changemasterpassword.h"
#include "hardwarekeydialog.h"
#include "esdbgenericmodule.h"
#include "esdbbookmarkmodule.h"
#include "esdbaccountmodule.h"
#include "generictypedesc.h"
#include "esdb/generictype/esdbgenerictypemodule.h"
#include "style.h"
#include "theme.h"

#define SIGNET_BACKUP_EXTENSION "sdb"
#define SIGNET_HC_BACKUP_EXTENSION "sdbhc"

bool MainWindow::uninitializedWipeSupported()
{
	int major, minor, step;
	SignetApplication::get()->getConnectedFirmwareVersion(major, minor, step);
	return (m_deviceType == SIGNETDEV_DEVICE_HC) && ((major > 0) || (minor > 1) || (step >=3));
}

MainWindow::MainWindow(QWidget *parent) :
	QMainWindow(parent),
	m_wipeProgress(nullptr),
	m_wipingWidget(nullptr),
	m_connected(false),
	m_quitting(false),
	m_saveWarned(false),
	m_fileMenu(nullptr),
	m_deviceMenu(nullptr),
	m_backupRestoreSupported(false),
	m_loggedInStack(nullptr),
	m_buttonWaitWidget(nullptr),
	m_waitHost(WaitNone),
	m_pendingActivity(-1),
	m_pendingOp(OpNone),
	m_justWiped(false),
	m_loggedIn(false),
	m_wasConnected(false),
	m_deviceState(SignetApplication::STATE_INVALID),
	m_buttonWaitPage(nullptr),
	m_backupProgress(nullptr),
	m_backupFile(nullptr),
	m_backupSealing(false),
	m_backupPrevState(SignetApplication::STATE_INVALID),
	m_restoreWidget(nullptr),
	m_restoreBlock(0),
	m_restoreFile(nullptr),
	m_uninitPrompt(nullptr),
	m_backupAction(nullptr),
	m_restoreAction(nullptr),
	m_logoutAction(nullptr),
	m_wipeDeviceAction(nullptr),
	m_eraseDeviceAction(nullptr),
	m_changePasswordAction(nullptr),
	m_hardwareKeyAction(nullptr),
	m_signetdevCmdToken(-1),
	m_startedExport(false),
	m_deviceType(SIGNETDEV_DEVICE_NONE)
{
	// Until loadSettings() reads the real value (the first page, "Looking
	// for your Signet", shows it).
	m_settings.autoLockMinutes = 10;
	m_settings.compactList = false;
	m_settings.theme = "dark";
	SignetApplication *app = SignetApplication::get();
	genericTypeDesc *g = new genericTypeDesc(-1);
	g->name = "generic";
	m_genericModule = new esdbGenericModule(g);
	m_genericTypeModule = new esdbGenericTypeModule();
	m_accountTypeModule = new esdbAccountModule();
	m_bookmarkTypeModule = new esdbBookmarkModule();

	connect(app, SIGNAL(deviceOpened(enum signetdev_device_type)), this, SLOT(deviceOpened(enum signetdev_device_type)));
	connect(app, SIGNAL(deviceClosed()), this, SLOT(deviceClosed()));
	connect(app, SIGNAL(signetdevCmdResp(signetdevCmdRespInfo)),
		this, SLOT(signetdevCmdResp(signetdevCmdRespInfo)));
	connect(app, SIGNAL(signetdevGetProgressResp(signetdevCmdRespInfo, signetdev_get_progress_resp_data)),
		this, SLOT(signetdevGetProgressResp(signetdevCmdRespInfo, signetdev_get_progress_resp_data)));
	connect(app, SIGNAL(signetdevStartupResp(signetdevCmdRespInfo, signetdev_startup_resp_data)),
		this, SLOT(signetdevStartupResp(signetdevCmdRespInfo, signetdev_startup_resp_data)));
	connect(app, SIGNAL(signetdevReadBlockResp(signetdevCmdRespInfo, QByteArray)),
		this, SLOT(signetdevReadBlockResp(signetdevCmdRespInfo, QByteArray)));
	connect(app, SIGNAL(signetdevReadAllUIdsResp(signetdevCmdRespInfo, int, QByteArray, QByteArray)),
		this, SLOT(signetdevReadAllUIdsResp(signetdevCmdRespInfo, int, QByteArray, QByteArray)));
	connect(app, SIGNAL(signetdevReadCleartextPasswordNames(signetdevCmdRespInfo, QVector<int>, QStringList)),
		this, SLOT(signetdevReadCleartextPasswordNames(signetdevCmdRespInfo, QVector<int>, QStringList)));
	connect(app, SIGNAL(connectionError()),
		this, SLOT(connectionError()));

	QObject::connect(&m_resetTimer, SIGNAL(timeout()), this, SLOT(resetTimer()));
	m_autoLockTimer.setSingleShot(true);
	QObject::connect(&m_autoLockTimer, SIGNAL(timeout()), this, SLOT(autoLockTimeout()));
	qApp->installEventFilter(this);

	m_systemLockTries = 0;
	m_systemLockRetry.setSingleShot(true);
	QObject::connect(&m_systemLockRetry, SIGNAL(timeout()), this, SLOT(lockForSystem()));
	m_systemLockWatcher = new SystemLockWatcher(this, this);
	QObject::connect(m_systemLockWatcher, SIGNAL(systemLocking(int)), this, SLOT(systemLocking(int)));

	QObject::connect(&m_connectingTimer, SIGNAL(timeout()), this, SLOT(connectingTimer()));
	QObject::connect(SignetApplication::get(), SIGNAL(keySettingsChanged()), this, SLOT(keySettingsChanged()));
	m_openAccountsTimer.setSingleShot(true);
	m_openAccountsTimer.setInterval(1500);
	QObject::connect(&m_openAccountsTimer, SIGNAL(timeout()), this, SLOT(openAccountsNow()));
	QMenuBar *bar = new QMenuBar();
	setMenuBar(bar);
	m_fileMenu = bar->addMenu("&File");

	m_settingsAction = m_fileMenu->addAction("&Settings");

	m_exportMenu = m_fileMenu->addMenu("&Export");
	m_exportMenu->setVisible(false);
	m_exportCSVAction = m_exportMenu->addAction("&CSV");

	m_importMenu = m_fileMenu->addMenu("&Import");
	m_importMenu->setVisible(false);

	m_importKeePassAction = m_importMenu->addAction("&KeePass 2.x Database");
	connect(m_importKeePassAction, SIGNAL(triggered(bool)),
		this, SLOT(importKeePassUI()));

#ifdef Q_OS_UNIX
	m_importPassAction = m_importMenu->addAction("&Pass Database");
	connect(m_importPassAction, SIGNAL(triggered(bool)),
		this, SLOT(importPassUI()));
	QString gpgId = PassImporter::getGPGId();
	m_passDatabaseFound = (gpgId.size() != 0);
#endif
	m_importCSVAction = m_importMenu->addAction("&CSV");
	connect(m_importCSVAction, SIGNAL(triggered(bool)),
		this, SLOT(importCSVUI()));

	QAction *minimize_action = m_fileMenu->addAction("Minimize &window");
	minimize_action->setShortcut(Qt::CTRL | Qt::Key_W);
	QObject::connect(minimize_action, SIGNAL(triggered(bool)), this, SLOT(background()));
	// The menu bar is hidden while the Signet is unlocked (the sidebar
	// has everything), so the window itself carries the shortcuts too.
	addAction(minimize_action);

	// Quitting locks the Signet: the app disconnects from it first.
	QAction *quit_action = m_fileMenu->addAction("Lock and e&xit");
	quit_action->setShortcut(Qt::CTRL | Qt::Key_Q);
	quit_action->setMenuRole(QAction::QuitRole);
	QObject::connect(quit_action, SIGNAL(triggered(bool)), this, SLOT(quit()));
	addAction(quit_action);

	connect(m_settingsAction, SIGNAL(triggered(bool)), this,
		SLOT(openSettingsUi()));

	connect(m_exportCSVAction, SIGNAL(triggered(bool)), this,
		SLOT(exportCSVUi()));

	m_deviceMenu = bar->addMenu("&Device");

	// Some of these don't get keyboard accelerators by design to avoid accidental activation

	m_logoutAction = m_deviceMenu->addAction("&Lock");
	m_logoutAction->setShortcut(Qt::CTRL | Qt::Key_L);
	QObject::connect(m_logoutAction, SIGNAL(triggered(bool)),
			 this, SLOT(logoutUi()));
	addAction(m_logoutAction);

	m_backupAction = m_deviceMenu->addAction("&Back up to a file\u2026");
	QObject::connect(m_backupAction, SIGNAL(triggered(bool)),
			 this, SLOT(backupDeviceUi()));

	m_restoreAction = m_deviceMenu->addAction("Restore from a backup file\u2026");
	QObject::connect(m_restoreAction, SIGNAL(triggered(bool)),
			 this, SLOT(restoreDeviceUi()));

	m_passwordSlots = m_deviceMenu->addAction("Password slots\u2026");
	QObject::connect(m_passwordSlots, SIGNAL(triggered(bool)),
			 this, SLOT(passwordSlotsUi()));

	m_changePasswordAction = m_deviceMenu->addAction("Change master password\u2026");
	QObject::connect(m_changePasswordAction, SIGNAL(triggered(bool)),
			 this, SLOT(changePasswordUi()));

	m_hardwareKeyAction = m_deviceMenu->addAction("YubiKey\u2026");
	QObject::connect(m_hardwareKeyAction, SIGNAL(triggered(bool)),
			 this, SLOT(hardwareKeyUi()));

	m_eraseDeviceAction = m_deviceMenu->addAction("Reset\u2026");
	QObject::connect(m_eraseDeviceAction, SIGNAL(triggered(bool)),
			 this, SLOT(eraseDeviceUi()));

	m_wipeDeviceAction = m_deviceMenu->addAction("Wipe\u2026");
	QObject::connect(m_wipeDeviceAction, SIGNAL(triggered(bool)),
			 this, SLOT(wipeDeviceUi()));

	QMenu *helpMenu = bar->addMenu("&Help");

	QAction *about_action = helpMenu->addAction("&About");
	connect(about_action, SIGNAL(triggered(bool)), this, SLOT(aboutUi()));

	m_logoutAction->setVisible(true);
	m_logoutAction->setDisabled(true);
	m_eraseDeviceAction->setVisible(false);
	m_wipeDeviceAction->setVisible(false);
	m_changePasswordAction->setVisible(false);
	m_hardwareKeyAction->setVisible(false);
	m_backupAction->setVisible(false);
	m_restoreAction->setVisible(false);
	m_passwordSlots->setVisible(false);
	enterDeviceState(SignetApplication::STATE_NEVER_SHOWN);
#ifdef Q_OS_UNIX
	enterDeviceState(SignetApplication::STATE_CONNECTING);
	m_deviceType = signetdev_open_connection();
	SignetApplication::get()->setDeviceType(m_deviceType);
	if (m_deviceType != SIGNETDEV_DEVICE_NONE) {
		::signetdev_startup(nullptr, &m_signetdevCmdToken);
		enterDeviceState(SignetApplication::STATE_STARTING_DEVICE);
	}
#endif

	loadSettings();
	applyWindowSizeRules();
	if (!m_settings.windowGeometry.size() || !restoreGeometry(m_settings.windowGeometry)) {
		QScreen *screen = QGuiApplication::screenAt(QCursor::pos());
		if (!screen) {
			screen = QGuiApplication::primaryScreen();
		}
		QRect deskRect = screen->availableGeometry();
		resize(qBound(minimumWidth(), Theme::px(1168), maximumWidth()),
		       qBound(minimumHeight(), Theme::px(760), qMax(minimumHeight(), deskRect.height())));
		move(deskRect.width() / 2 - width() / 2 + deskRect.left(),
		     deskRect.height() / 2 - height() / 2 + deskRect.top());
	}
	// The size rules are checked again after the saved size is put back.
	applyWindowSizeRules();
	if (windowState() & Qt::WindowMaximized) {
		setWindowState(windowState() & ~Qt::WindowMaximized);
	}
}

//
// The window is 1024 to 1600 pixels wide (at 100% screen scaling) and at
// least 600 tall, but never bigger than the screen. It can't be maximized:
// the layout is made for these widths. Double-clicking the top or bottom
// edge still makes it as tall as the screen.
//
void MainWindow::applyWindowSizeRules()
{
	QScreen *screen = this->screen() ? this->screen() : QGuiApplication::primaryScreen();
	QRect avail = screen->availableGeometry();
	int minW = qMin(Theme::px(1024), avail.width());
	int minH = qMin(Theme::px(600), avail.height());
	setMinimumSize(minW, minH);
	setMaximumWidth(qMax(minW, Theme::px(1600)));
	setWindowFlags(Qt::Window | Qt::CustomizeWindowHint | Qt::WindowTitleHint | Qt::WindowSystemMenuHint |
		       Qt::WindowMinimizeButtonHint | Qt::WindowCloseButtonHint);
}

QWidget *MainWindow::centered(QWidget *w, int maxWidth)
{
	QWidget *outer = new QWidget();
	QHBoxLayout *row = new QHBoxLayout(outer);
	row->setContentsMargins(Theme::px(32), Theme::px(40), Theme::px(32), Theme::px(24));
	w->setMaximumWidth(Theme::px(maxWidth));
	row->addStretch(1);
	row->addWidget(w, 100);
	row->addStretch(1);
	return outer;
}

void MainWindow::updateMenuBar()
{
#ifndef Q_OS_MACOS
	// No menu bar on Windows and Linux: unlocked, the sidebar has what
	// the menus have, and locked, the corner of the page does.
	if (menuBar()) {
		menuBar()->setVisible(false);
	}
	updateLockedCorner();
#endif
}

QString MainWindow::csvQuote(const QString &s)
{
	if (s.contains(QChar('"'))) {
		QString sEsc;
		for (QChar c : s) {
			sEsc.append(c);
			if(c == '"') {
				sEsc.append('"');
			}
		}
		return '"' + sEsc + '"';
	} else {
		return '"' + s + '"';
	}
}

void MainWindow::connectionError()
{
	if (!m_resetTimer.isActive()) {
		m_wasConnected = true;
		enterDeviceState(SignetApplication::STATE_CONNECTING);
		m_deviceType = signetdev_open_connection();
		SignetApplication::get()->setDeviceType(m_deviceType);
		if (m_deviceType != SIGNETDEV_DEVICE_NONE) {
			::signetdev_startup(nullptr, &m_signetdevCmdToken);
			enterDeviceState(SignetApplication::STATE_STARTING_DEVICE);
		}
	}
}

#ifdef _WIN32
// Qt 6 changed the type of result, and a function with the old type would
// quietly never be called, so Windows would never report the Signet plugged in.
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
bool MainWindow::nativeEvent(const QByteArray & eventType, void *message, qintptr *result)
#else
bool MainWindow::nativeEvent(const QByteArray & eventType, void *message, long *result)
#endif
{
	Q_UNUSED(result);
	if (eventType == QByteArray("windows_generic_MSG")) {
		MSG *msg = (MSG *) message;
		signetdev_filter_window_messasage(msg->message, msg->wParam, msg->lParam);
	}
	return false;
}
#endif

void MainWindow::deviceOpened(enum signetdev_device_type dev_type)
{
	m_deviceType = dev_type;
	SignetApplication::get()->setDeviceType(m_deviceType);
	::signetdev_startup(nullptr, &m_signetdevCmdToken);
	enterDeviceState(SignetApplication::STATE_STARTING_DEVICE);
}

void MainWindow::deviceClosed()
{
	m_deviceType = SIGNETDEV_DEVICE_NONE;
	SignetApplication::get()->setDeviceType(m_deviceType);
	emit connectionError();
}

void MainWindow::signetdevGetProgressResp(signetdevCmdRespInfo info, signetdev_get_progress_resp_data data)
{
	if (info.token != m_signetdevCmdToken) {
		return;
	}
	m_signetdevCmdToken = -1;
	int resp_code = info.resp_code;

	if (m_deviceState == SignetApplication::STATE_WIPING) {
		switch (resp_code) {
		case OKAY:
			m_wipeProgress->setRange(0, data.total_progress_maximum);
			m_wipeProgress->setValue(data.total_progress);
			m_wipeProgress->update();
			::signetdev_get_progress(nullptr, &m_signetdevCmdToken, data.total_progress, DS_WIPING);
			break;
		case INVALID_STATE:
			enterDeviceState(SignetApplication::STATE_UNINITIALIZED);
			break;
		case SIGNET_ERROR_DISCONNECT:
		case SIGNET_ERROR_QUIT:
			return;
		default:
			abort();
			return;
		}
	}
}

void MainWindow::signetdevReadBlockResp(signetdevCmdRespInfo info, QByteArray block)
{
	if (info.token != m_signetdevCmdToken) {
		return;
	}
	m_signetdevCmdToken = -1;

	int code = info.resp_code;
	switch (code) {
	case OKAY: {
		int rc;
		if (m_backupSealing) {
			m_backupPlain.append(block);
			rc = block.size();
		} else {
			rc = m_backupFile->write(block);
		}
		if (rc == -1) {
			QMessageBox * box = SignetApplication::messageBox(QMessageBox::Critical, "Back up your Signet", "The backup didn\u2019t finish",
				"Signet Vibe couldn\u2019t write to the backup file, so it was removed. Check that the drive isn\u2019t full, then try again.", this);
			connect(box, SIGNAL(finished(int)), this, SLOT(backupError()));
			m_backupFile->close();
			m_backupFile->remove();
			delete m_backupFile;
			m_backupFile = nullptr;
			BackupSeal::wipe(m_backupPlain);
			::signetdev_end_device_backup(nullptr, &m_signetdevCmdToken);
			return;
		}
		m_backupBlock++;
		m_backupProgress->setMinimum(0);
		m_backupProgress->setMaximum(::signetdev_device_num_storage_blocks()-1);
		m_backupProgress->setValue(m_backupBlock);
		if (m_backupBlock > (::signetdev_device_num_storage_blocks()-1)) {
			::signetdev_end_device_backup(nullptr, &m_signetdevCmdToken);
		} else {
			::signetdev_read_block(nullptr, &m_signetdevCmdToken, m_backupBlock);
		}
	}
	break;
	case BUTTON_PRESS_CANCELED:
	case BUTTON_PRESS_TIMEOUT:
	case SIGNET_ERROR_DISCONNECT:
	case SIGNET_ERROR_QUIT:
		m_backupFile->close();
		m_backupFile->remove();
		delete m_backupFile;
		m_backupFile = nullptr;
		BackupSeal::wipe(m_backupPlain);
		break;
	default:
		m_backupFile->close();
		m_backupFile->remove();
		delete m_backupFile;
		m_backupFile = nullptr;
		BackupSeal::wipe(m_backupPlain);
		abort();
		return;
	}
}

void MainWindow::signetdevCmdResp(signetdevCmdRespInfo info)
{
	if (info.token != m_signetdevCmdToken) {
		return;
	}
	m_signetdevCmdToken = -1;

	bool do_abort = false;
	int code = info.resp_code;

	switch (code) {
	case OKAY:
	case BUTTON_PRESS_CANCELED:
	case BUTTON_PRESS_TIMEOUT:
	case SIGNET_ERROR_DISCONNECT:
	case SIGNET_ERROR_QUIT:
	case DEVICE_NOT_WIPED:
		break;
	default:
		do_abort = true;
		return;
	}

	switch (info.cmd) {
	case SIGNETDEV_CMD_DISCONNECT:
		enterDeviceState(SignetApplication::STATE_DISCONNECTED);
		emit close();
		break;
	case SIGNETDEV_CMD_WRITE_BLOCK:
		if (code == OKAY) {
			m_restoreBlock++;
			m_restoreProgress->setMinimum(0);
			m_restoreProgress->setMaximum(::signetdev_device_num_storage_blocks());

			m_restoreProgress->setValue(m_restoreBlock);
			if (m_restoreBlock < ::signetdev_device_num_storage_blocks()) {
				QByteArray block(::signetdev_device_block_size(), 0);
				int sz = m_restoreFile->read(block.data(), block.length());
				if (sz == ::signetdev_device_block_size()) {
					::signetdev_write_block(nullptr, &m_signetdevCmdToken, m_restoreBlock, block.data());
				} else {
					QMessageBox *box = SignetApplication::messageBox(QMessageBox::Critical, "Restore from a backup", "The restore didn\u2019t finish",
						"Signet Vibe couldn\u2019t read the backup file.", this);
					connect(box, SIGNAL(finished(int)), this, SLOT(restoreError()));
				}
			} else {
				::signetdev_end_device_restore(nullptr, &m_signetdevCmdToken);
			}
		}
		break;
	case SIGNETDEV_CMD_BEGIN_DEVICE_BACKUP:
		endButtonWait();
		if (code == OKAY) {
			m_backupPrevState = m_deviceState;
			enterDeviceState(SignetApplication::STATE_BACKING_UP);
			m_backupBlock = 0;
			::signetdev_read_block(nullptr, &m_signetdevCmdToken, m_backupBlock);
		} else {
			do_abort = do_abort && (code != BUTTON_PRESS_CANCELED && code != BUTTON_PRESS_TIMEOUT);
			if (m_backupFile) {
				m_backupFile->close();
				m_backupFile->remove();
				delete m_backupFile;
				m_backupFile = nullptr;
			}
		}
		break;
	case SIGNETDEV_CMD_END_DEVICE_BACKUP: {
		if (m_backupFile && m_backupSealing) {
			// Seals the blocks kept in memory and writes them out. On
			// failure the file is removed.
			if (code == OKAY) {
				writeSealedBackup();
			} else {
				m_backupFile->close();
				m_backupFile->remove();
				delete m_backupFile;
				m_backupFile = nullptr;
			}
		}
		BackupSeal::wipe(m_backupPlain);
		// The file is still open only if every block was written.
		bool saved = (m_backupFile != nullptr);
		QString path;
		if (m_backupFile) {
			path = m_backupFile->fileName();
			m_backupFile->close();
			delete m_backupFile;
			m_backupFile = nullptr;
		}
		if (code == OKAY) {
			if (saved) {
				QDateTime now = QDateTime::currentDateTime();
				m_settings.lastBackup = now;
				m_settings.lastBackupFile = path;
				saveSettings();
			}
			enterDeviceState(m_backupPrevState);
		}
	}
	break;
	case SIGNETDEV_CMD_BEGIN_DEVICE_RESTORE:
		endButtonWait();
		if (code == OKAY) {
			enterDeviceState(SignetApplication::STATE_RESTORING);
			m_restoreBlock = 0;
			m_restoreProgress->setMinimum(0);
			m_restoreProgress->setMaximum(signetdev_device_num_data_blocks());
			m_restoreProgress->setValue(m_restoreBlock);
			QByteArray block(::signetdev_device_block_size(), 0);
			qint64 sz = m_restoreFile->read(block.data(), block.length());
			if (sz == ::signetdev_device_block_size()) {
				::signetdev_write_block(nullptr, &m_signetdevCmdToken, m_restoreBlock, block.data());
			} else {
				QMessageBox *box = SignetApplication::messageBox(QMessageBox::Critical, "Restore from a backup", "The restore didn\u2019t finish",
						"Signet Vibe couldn\u2019t read the backup file.", this);
				connect(box, SIGNAL(finished(int)), this, SLOT(restoreError()));
			}
		} else {
			do_abort = do_abort && (code != BUTTON_PRESS_CANCELED && code != BUTTON_PRESS_TIMEOUT);
			if (m_restoreFile) {
				m_restoreFile->close();
				delete m_restoreFile;
				m_restoreFile = nullptr;
			}
		}
		break;
	case SIGNETDEV_CMD_END_DEVICE_RESTORE:
		if (code == OKAY) {
			::signetdev_startup(nullptr, &m_signetdevCmdToken);
		}
		break;
	case SIGNETDEV_CMD_LOGOUT:
		if (code == OKAY) {
			enterDeviceState(SignetApplication::STATE_LOGGED_OUT);
			if (m_pendingOp != OpNone) {
				// Locked for a wipe, reset or restore: go on with it.
				continuePendingOp();
			}
		} else {
			m_pendingOp = OpNone;
			closeConfirm();
		}
		break;
	case SIGNETDEV_CMD_WIPE:
		endButtonWait();
		if (code == OKAY) {
			m_justWiped = true;
			enterDeviceState(SignetApplication::STATE_WIPING);
		}
		break;
	}
	if (do_abort) {
		abort();
	}
}

void MainWindow::writeSealedBackup()
{
	QByteArray sealed = BackupSeal::seal(m_backupPlain, m_settings.backupSeal);
	BackupSeal::wipe(m_backupPlain);
	if (!sealed.isEmpty() && m_backupFile->write(sealed) == sealed.size() && m_backupFile->flush()) {
		return;
	}
	m_backupFile->close();
	m_backupFile->remove();
	delete m_backupFile;
	m_backupFile = nullptr;
	SignetApplication::messageBox(QMessageBox::Critical, "Back up your Signet", "The backup didn\u2019t finish",
		sealed.isEmpty() ?
		QString("Signet Vibe couldn\u2019t seal the backup, so nothing was saved. Set up Seal backups again under "
			"Device and backups, then try again.") :
		QString("Signet Vibe couldn\u2019t write to the backup file, so it was removed. Check that the drive "
			"isn\u2019t full, then try again."), this);
}

void MainWindow::restoreError()
{
	::signetdev_end_device_restore(nullptr, &m_signetdevCmdToken);
}

void MainWindow::backupError()
{
	::signetdev_end_device_backup(nullptr, &m_signetdevCmdToken);
}

#include "genericfields.h"
#include "generic.h"
#include <QVector>

void MainWindow::signetdevReadAllUIdsResp(signetdevCmdRespInfo info, int id, QByteArray data, QByteArray mask)
{
	if (info.token != m_signetdevCmdToken) {
		return;
	}

	if (info.resp_code != OKAY) {
		endButtonWait();
		zipClose(m_backupZipFile, NULL);
		m_backupZipFile = nullptr;
		// Canceled or failed: don't leave a half-written file behind.
		if (!m_exportFileName.isEmpty()) {
			QFile::remove(m_exportFileName);
		}
		m_startedExport = false;
		enterDeviceState(SignetApplication::STATE_LOGGED_IN);
		return;
	}

	if (m_startedExport) {
		endButtonWait();
		enterDeviceState(SignetApplication::STATE_EXPORTING);
		m_backupProgress->setMaximum(info.messages_remaining);
		m_backupProgress->setMinimum(0);
		m_backupProgress->setValue(0);
		m_startedExport = false;
		m_exportData.clear();
	} else {
		m_backupProgress->setValue(m_backupProgress->maximum() - info.messages_remaining);
	}

	if (id >= MIN_UID && id <= MAX_UID) {
		block *blk = new block();
		blk->data = data;
		blk->mask = mask;
		esdbEntry_1 tmp(id);
		tmp.fromBlock(blk);

		esdbTypeModule *typeModule = nullptr;
		QString typeName;

		// A damaged entry (too short to hold its own header) is skipped.
		// decodeEntry() below also returns nullptr for damaged entries.
		switch (blk->readError ? -1 : tmp.type) {
		case ESDB_TYPE_ACCOUNT:
			typeModule = m_accountTypeModule;
			break;
		case ESDB_TYPE_BOOKMARK:
			typeModule = m_bookmarkTypeModule;
			break;
		case ESDB_TYPE_GENERIC:
			typeModule = m_genericModule;
			break;
		case ESDB_TYPE_GENERIC_TYPE_DESC:
			typeModule = m_genericTypeModule;
			break;
		}
		if (typeModule != nullptr) {
			esdbEntry *entry = typeModule->decodeEntry(id, tmp.revision, nullptr, blk);
			if (entry) {
				esdbTypeModule *entryTypeModule = m_loggedInWidget->esdbEntryToModule(entry);
				QString moduleName = entryTypeModule->name();
				exportType &exportType = m_exportData[moduleName];
				QVector<genericField> fields;
				entry->getFields(fields);
				for (genericField field : fields) {
					auto iter = exportType.m_exportFieldMap.find(field.name);
					if (iter == exportType.m_exportFieldMap.end()) {
						exportType.m_exportField.push_back(field.name);
						exportType.m_exportFieldMap[field.name] = exportType.m_exportField.size() - 1;
					}
				}
				exportType.m_data.push_back(QVector<QString>());
				QVector<QString> &csvEntry = exportType.m_data.back();
				csvEntry.resize(exportType.m_exportField.size() + 1);
				for (genericField field : fields) {
					int index = exportType.m_exportFieldMap[field.name];
					csvEntry[index] = field.value;
				}
				// This copy is only needed for the export, so wipe and free it.
				entry->clearSecrets();
				delete entry;
			}
		}
		blk->data.fill(0);
		delete blk;
	}
	if (!info.messages_remaining) {
		QMap<QString, exportType>::iterator exportType;
		for (auto x = m_exportData.begin(); x != m_exportData.end(); x++) {
			QDateTime current = QDateTime::currentDateTime();
			zip_fileinfo zfi = { 0 };
			zfi.tmz_date.tm_year = current.date().year();
			zfi.tmz_date.tm_mon = current.date().month() - 1;
			zfi.tmz_date.tm_mday = current.date().day();
			zfi.tmz_date.tm_hour = current.time().hour();
			zfi.tmz_date.tm_min = current.time().minute();
			zfi.tmz_date.tm_sec = current.time().second();
			zipOpenNewFileInZip(m_backupZipFile,
				(x.key() + ".csv").toLatin1().data(),
				&zfi,
				NULL, 0, NULL, 0, NULL,
				Z_DEFLATED,
				Z_DEFAULT_COMPRESSION);

			auto exportType = x.value();
			QString outStr;
			QTextStream out(&outStr);
			for (auto x : exportType.m_exportField) {
				out << csvQuote(x) << ",";
			}
			out << Qt::endl;
			for (auto entry : exportType.m_data) {
				for (auto value : entry) {
					out << csvQuote(value) << ",";
				}
				out << Qt::endl;
			}
			out.flush();
			QByteArray outUTF8 = outStr.toUtf8();
			zipWriteInFileInZip(m_backupZipFile, outUTF8.data() , outUTF8.size());
			zipCloseFileInZip(m_backupZipFile);
			outUTF8.fill(0);
			outStr.fill(QChar(0));

		}
		zipClose(m_backupZipFile, NULL);
		m_backupZipFile = nullptr;
		// Wipe the exported passwords from memory now the file is written.
		for (auto x = m_exportData.begin(); x != m_exportData.end(); x++) {
			for (QVector<QString> &row : x.value().m_data) {
				for (QString &value : row) {
					value.fill(QChar(0));
				}
			}
		}
		m_exportData.clear();
		enterDeviceState(SignetApplication::STATE_LOGGED_IN);
		if (m_loggedInWidget) {
			QFileInfo fi(m_exportFileName);
			m_loggedInWidget->devicePage()->showDone(DevicePage::Export, "Exported to " + fi.fileName(),
				"In " + DevicePage::folderText(fi.absolutePath()) + ". It isn\u2019t encrypted, so delete it "
				"once you\u2019re done with it.");
		}
	}
}

void MainWindow::signetdevStartupResp(signetdevCmdRespInfo info, signetdev_startup_resp_data resp)
{
	if (info.token != m_signetdevCmdToken) {
		return;
	}
	m_signetdevCmdToken = -1;
	int code = info.resp_code;
	SignetApplication *app = SignetApplication::get();
	QByteArray salt;
	int keyLength;
	int saltLength;
	int root_block_format = resp.root_block_format;
	int device_state = resp.device_state;
	int db_format = resp.db_format;
	if (root_block_format == 1) {
		saltLength = AES_128_KEY_SIZE;
		keyLength = AES_128_KEY_SIZE;
	} else {
		saltLength = AES_256_KEY_SIZE;
		keyLength = AES_256_KEY_SIZE;
	}
	salt = QByteArray((const char *)resp.salt, saltLength);
	app->setBootMode(resp.boot_mode);
	app->setSaltLength(saltLength);
	app->setSalt(salt);
	app->setHashfn(QByteArray((const char *)resp.hashfn, HASH_FN_SZ));
	// Which Signet this is, as far as the app can tell (see unlockmemory.h).
	UnlockMemory::Signet seen;
	m_connectedSignetId = UnlockMemory::describe(app->getHashfn(), salt, &seen) ? seen.id : QString();
	app->setKeyLength(keyLength);
	app->setDBFormat(db_format);
	app->setConnectedFirmwareVersion(resp.fw_major_version, resp.fw_minor_version, resp.fw_step_version);


	switch (m_deviceType) {
	case SIGNETDEV_DEVICE_HC:
		if (resp.fw_major_version > 0) {
			m_backupRestoreSupported = true;
		} else if (resp.fw_major_version == 0 && resp.fw_minor_version >= 2) {
			m_backupRestoreSupported = true;
		} else {
			m_backupRestoreSupported = false;
		}
		break;
	case SIGNETDEV_DEVICE_ORIGINAL:
		m_backupRestoreSupported = true;
		break;
	default:
		break;
	}

	if (m_restoreFile) {
		m_restoreFile->close();
		delete m_restoreFile;
		m_restoreFile = nullptr;
	}

	switch (code) {
	case UNKNOWN_DB_FORMAT:
		enterDeviceState(SignetApplication::STATE_UNINITIALIZED);
		break;
	case OKAY:
		switch (device_state) {
		case DS_LOGGED_OUT:
			enterDeviceState(SignetApplication::STATE_LOGGED_OUT);
			break;
		case DS_UNINITIALIZED:
			enterDeviceState(SignetApplication::STATE_UNINITIALIZED);
			break;
		case DS_BOOTLOADER:
			enterDeviceState(SignetApplication::STATE_BOOTLOADER);
			break;
		}
		break;
	case BUTTON_PRESS_CANCELED:
	case BUTTON_PRESS_TIMEOUT:
	case SIGNET_ERROR_DISCONNECT:
	case SIGNET_ERROR_QUIT:
		return;
	default:
		abort();
		return;
	}
}

void MainWindow::showEvent(QShowEvent *event)
{
#ifdef _WIN32
	if (!event->spontaneous()) {
		if (m_deviceState == SignetApplication::STATE_NEVER_SHOWN) {
			enterDeviceState(SignetApplication::STATE_CONNECTING);
			signetdev_win32_set_window_handle((HANDLE)winId());
			m_deviceType = signetdev_open_connection();
			SignetApplication::get()->setDeviceType(m_deviceType);
			if (m_deviceType != SIGNETDEV_DEVICE_NONE) {
				deviceOpened(m_deviceType);
			}
		}
	}
#else
	Q_UNUSED(event);
#endif
}

void MainWindow::messageReceived(QString message)
{
	if (message == QString("open")) {
		open();
	} else if (message == QString("close")) {
		quit();
	}
}

void MainWindow::quit()
{
	SafeActions::clearClipboard();
	m_quitting = true;
	emit close();
}

void MainWindow::changePasswordUi()
{
	ChangeMasterPassword *cmp = new ChangeMasterPassword(this);
	connect(cmp, SIGNAL(abort()), this, SLOT(abort()));
	connect(cmp, SIGNAL(saltChanged()), this, SLOT(noteChallengeRefreshed()));
	connect(cmp, &ChangeMasterPassword::passwordChanged, this, [this]() {
		if (m_loggedInWidget) {
			m_loggedInWidget->notifyDone("Master password changed", "Use the new one next time you unlock.");
		}
	});
	connect(cmp, SIGNAL(finished(int)), this, SLOT(refreshDevicePage()));
	connect(cmp, SIGNAL(finished(int)), cmp, SLOT(deleteLater()));
	cmp->show();
}

bool MainWindow::challengeRefreshDue() const
{
	int days = m_settings.challengeRefreshDays;
	return days > 0 && m_settings.lastChallengeRefresh.isValid() &&
	       m_settings.lastChallengeRefresh.daysTo(QDateTime::currentDateTime()) >= days;
}

void MainWindow::setPendingChallengeRefresh(const QString &password, const QByteArray &loginKey)
{
	clearPendingChallengeRefresh();
	m_refreshPassword = password;
	m_refreshLoginKey = loginKey;
}

void MainWindow::clearPendingChallengeRefresh()
{
	HwKey::wipe(m_refreshPassword);
	HwKey::wipe(m_refreshLoginKey);
}

void MainWindow::noteChallengeRefreshed()
{
	m_settings.lastChallengeRefresh = QDateTime::currentDateTime();
	saveSettings();
	refreshDevicePage();
}

void MainWindow::startChallengeRefresh()
{
	if (m_refreshLoginKey.isEmpty() || m_challengeRefresh ||
	    m_deviceState != SignetApplication::STATE_LOGGED_IN) {
		clearPendingChallengeRefresh();
		return;
	}
	int days = m_settings.lastChallengeRefresh.isValid() ?
		(int)m_settings.lastChallengeRefresh.daysTo(QDateTime::currentDateTime()) : 0;
	m_challengeRefresh = new ChallengeRefresh(this, m_refreshPassword, m_refreshLoginKey, days);
	clearPendingChallengeRefresh();
	connect(m_challengeRefresh, SIGNAL(refreshed()), this, SLOT(noteChallengeRefreshed()));
	connect(m_challengeRefresh, SIGNAL(finished()), this, SLOT(challengeRefreshFinished()));
	connect(m_challengeRefresh, SIGNAL(abort()), this, SLOT(abort()));
	connect(m_challengeRefresh, &ChallengeRefresh::notify, this, [this](const QString &title, const QString &text) {
		if (m_loggedInWidget) {
			m_loggedInWidget->notifyDone(title, text);
		}
	});
	m_challengeRefresh->start();
}

void MainWindow::challengeRefreshFinished()
{
	if (m_challengeRefresh) {
		m_challengeRefresh->deleteLater();
		m_challengeRefresh = nullptr;
	}
}

bool MainWindow::confirmUnlockSettings(const QString &title, QWidget *parent)
{
	SignetApplication *app = SignetApplication::get();
	UnlockMemory::Signet now;
	if (!UnlockMemory::describe(app->getHashfn(), app->getSalt(), &now)) {
		return true; // the unlock itself refuses settings it can't read
	}
	QStringList reasons = UnlockMemory::weakerReasons(m_settings.knownSignets, now);
	if (reasons.isEmpty() || now.id == m_weakerConfirmedId) {
		return true;
	}
	QMessageBox box(QMessageBox::Warning, title,
			"This Signet asks for less than this computer has seen before", QMessageBox::NoButton,
			parent ? parent : this);
	box.setInformativeText(reasons.join(" ") + "\n\nIf you changed this yourself, for example on another "
			       "computer or by restoring an older backup to this Signet, you can go on. If you "
			       "didn\u2019t, stop: this may not be your Signet, or someone may have changed it. "
			       "Nothing has been sent to it yet.");
	QPushButton *stop = box.addButton("Stop", QMessageBox::RejectRole);
	box.addButton("Go on anyway", QMessageBox::AcceptRole);
	box.setDefaultButton(stop);
	box.exec();
	if (box.clickedButton() == stop) {
		return false;
	}
	// Asked once per Signet while the app runs; a successful unlock
	// then updates the note.
	m_weakerConfirmedId = now.id;
	return true;
}

void MainWindow::rememberUnlockedSignet()
{
	SignetApplication *app = SignetApplication::get();
	UnlockMemory::Signet now;
	if (UnlockMemory::describe(app->getHashfn(), app->getSalt(), &now)) {
		UnlockMemory::remember(m_settings.knownSignets, now);
		m_connectedSignetId = now.id;
		saveSettings();
	}
}

void MainWindow::keySettingsChanged()
{
	// This app has just changed the Signet's settings (new password,
	// YubiKey or challenge), so they're expected: note them in place of
	// the old ones, whose salt is gone.
	SignetApplication *app = SignetApplication::get();
	UnlockMemory::Signet now;
	if (UnlockMemory::describe(app->getHashfn(), app->getSalt(), &now)) {
		UnlockMemory::remember(m_settings.knownSignets, now, m_connectedSignetId);
		m_connectedSignetId = now.id;
		saveSettings();
	}
}

void MainWindow::hardwareKeyUi()
{
	HardwareKeyDialog *d = new HardwareKeyDialog(this);
	connect(d, SIGNAL(abort()), this, SLOT(abort()));
	connect(d, SIGNAL(saltChanged()), this, SLOT(noteChallengeRefreshed()));
	connect(d, SIGNAL(finished(int)), this, SLOT(refreshDevicePage()));
	connect(d, SIGNAL(finished(int)), d, SLOT(deleteLater()));
	d->show();
}

void MainWindow::closeEvent(QCloseEvent *event)
{

#ifndef Q_OS_MACOS
	if (m_quitting) {
#endif
		switch (m_deviceState) {
		case SignetApplication::STATE_CONNECTING:
			enterDeviceState(SignetApplication::STATE_DISCONNECTED);
			break;
		case SignetApplication::STATE_DISCONNECTED:
			break;
		default:
			event->ignore();
			::signetdev_disconnect(nullptr, &m_signetdevCmdToken);
			return;
		}
		m_settings.windowGeometry = saveGeometry();
		saveSettings();
		signetdev_close_connection();
		SignetApplication::get()->quit();
		event->accept();
#ifndef Q_OS_MACOS
	} else {
		emit hide();
		event->ignore();
	}
#endif
}

MainWindow::~MainWindow()
{
	delete m_genericTypeModule;
	delete m_accountTypeModule;
	delete m_bookmarkTypeModule;
}

void MainWindow::restartAutoLockTimer()
{
	int minutes = m_settings.autoLockMinutes;
	UnlockPage::setFooterMinutes(minutes);
	if (m_deviceState == SignetApplication::STATE_LOGGED_IN && minutes > 0) {
		m_autoLockTimer.start(minutes * 60 * 1000);
	} else {
		m_autoLockTimer.stop();
	}
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
	// Any keyboard or mouse use in the app counts as activity.
	switch (event->type()) {
	case QEvent::KeyPress:
	case QEvent::MouseButtonPress:
	case QEvent::MouseMove:
	case QEvent::Wheel:
		if (m_autoLockTimer.isActive()) {
			restartAutoLockTimer();
		}
		break;
	default:
		break;
	}
	return QMainWindow::eventFilter(watched, event);
}

void MainWindow::autoLockTimeout()
{
	if (m_deviceState != SignetApplication::STATE_LOGGED_IN) {
		return;
	}
	// Don't interrupt something waiting for a button press on the device.
	if (m_buttonWaitWidget || m_signetdevCmdToken != -1) {
		m_autoLockTimer.start(60 * 1000);
		return;
	}
	logoutUi();
}

void MainWindow::systemLocking(int reason)
{
	Q_UNUSED(reason);
	// The computer is locking or going to sleep: lock the Signet now,
	// rather than when the idle timer runs out.
	m_systemLockTries = 0;
	lockForSystem();
}

void MainWindow::lockForSystem()
{
	if (m_deviceState != SignetApplication::STATE_LOGGED_IN) {
		return;
	}
	// Nobody is there to press the button: stop waiting for it.
	if (m_buttonWaitWidget) {
		::signetdev_cancel_button_wait();
		endButtonWait();
	}
	if (m_signetdevCmdToken != -1) {
		// Something is still talking to the Signet. Try again shortly,
		// for up to 15 seconds.
		if (++m_systemLockTries < 60) {
			m_systemLockRetry.start(250);
		}
		return;
	}
	logoutUi();
}

void MainWindow::logoutUi()
{
	if (m_deviceState == SignetApplication::STATE_LOGGED_IN) {
		::signetdev_logout(nullptr, &m_signetdevCmdToken);
	}
}

void MainWindow::open()
{
	show();
	setWindowState((windowState() & ~Qt::WindowMinimized) | Qt::WindowActive);
	raise();
	activateWindow();
}

void MainWindow::buttonWaitTimeout()
{
	endButtonWait();
}

void MainWindow::buttonWaitCancel()
{
	::signetdev_cancel_button_wait();
	endButtonWait();
}

void MainWindow::signetDevEvent(int code)
{
	switch (code) {
	case 1:
		open();
		break;
	}
}

void MainWindow::background()
{
	showMinimized();
	if (getSettings()->minimizeToTray) {
		hide();
	}
}

extern "C" {
#include "signetdev/host/signetdev.h"
}

void MainWindow::saveSettings()
{
	// Every setting goes in this one file, next to the program (see
	// appdirs.h). If that folder can't be used, the person was told when
	// the app started, and the settings last until it closes.
	if (!AppDirs::folderProblem().isEmpty()) {
		return;
	}
	QJsonDocument doc;
	QJsonObject obj;
	// Where the last backup was saved; the next one starts there.
	obj.insert("localBackupPath", QJsonValue(m_settings.localBackupPath));
	obj.insert("lastBackup", QJsonValue(m_settings.lastBackup.isValid() ?
		m_settings.lastBackup.toString(Qt::ISODate) : QString()));
	obj.insert("lastBackupFile", QJsonValue(m_settings.lastBackupFile));
	obj.insert("activeKeyboardLayout", QJsonValue(m_settings.activeKeyboardLayout));
	obj.insert("autoLockMinutes", QJsonValue(m_settings.autoLockMinutes));
	obj.insert("challengeRefreshDays", QJsonValue(m_settings.challengeRefreshDays));
	obj.insert("lastChallengeRefresh", QJsonValue(m_settings.lastChallengeRefresh.isValid() ?
		m_settings.lastChallengeRefresh.toString(Qt::ISODate) : QString()));
#ifndef Q_OS_MACOS
	obj.insert("minimizeToTray", QJsonValue(m_settings.minimizeToTray));
#endif
	obj.insert("windowGeometry", QJsonValue(QLatin1String(m_settings.windowGeometry.toBase64())));
	obj.insert("sidebarWidth", QJsonValue(m_settings.sidebarWidth));
	QJsonArray pinned;
	for (int id : m_settings.pinnedEntries) {
		pinned.append(QJsonValue(id));
	}
	obj.insert("pinnedEntries", pinned);
	obj.insert("accentColor", QJsonValue(m_settings.accentColor));
	obj.insert("theme", QJsonValue(m_settings.theme));
	obj.insert("compactList", QJsonValue(m_settings.compactList));
	obj.insert("knownSignets", UnlockMemory::toJson(m_settings.knownSignets));
	if (m_settings.backupSeal.mode != BackupSeal::MODE_OFF) {
		// Only the padlock: it seals backups but can't open them.
		const BackupSeal::Padlock &seal = m_settings.backupSeal;
		QJsonObject s;
		s.insert("mode", seal.mode == BackupSeal::MODE_YUBIKEY ? "yubikey" : "code");
		s.insert("padlock", QString::fromLatin1(seal.publicKey.toBase64()));
		if (seal.mode == BackupSeal::MODE_YUBIKEY) {
			s.insert("sealSalt", QString::fromLatin1(seal.sealSalt.toBase64()));
			s.insert("slot", seal.slot);
			s.insert("padMode", seal.padMode);
		}
		obj.insert("sealBackups", s);
	} else if (!m_settings.backupSealDamaged.isEmpty()) {
		obj.insert("sealBackups", m_settings.backupSealDamaged);
	}

	QJsonObject keyboardLayouts;
	for (QMap<QString, keyboardLayout>::iterator v = m_settings.keyboardLayouts.begin();
	     v != m_settings.keyboardLayouts.end();
	     v++) {
		QString name = v.key();
		QJsonArray layout;
		for (signetdev_key key : (*v)) {
			QJsonArray jKey;
			jKey.append(QJsonValue(QString(QChar(key.key))));
			jKey.append(QJsonValue(key.phy_key[0].scancode));
			jKey.append(QJsonValue(key.phy_key[0].modifier));
			jKey.append(QJsonValue(key.phy_key[1].scancode));
			jKey.append(QJsonValue(key.phy_key[1].modifier));
			layout.append(jKey);
		}
		keyboardLayouts.insert(v.key(), layout);
	}
	obj.insert("keyboardLayouts", keyboardLayouts);

	doc.setObject(obj);
	if (!AppDirs::writeConfig(doc.toJson()) && !m_saveWarned) {
		// Said once: the settings are saved after most changes.
		m_saveWarned = true;
		QMessageBox box(QMessageBox::Warning, "Settings", "Couldn\u2019t save the settings", QMessageBox::Ok, this);
		box.setInformativeText("Signet Vibe couldn\u2019t write " + QDir::toNativeSeparators(AppDirs::configFile()) +
				       ". Check that the folder exists and isn\u2019t read-only.");
		box.exec();
	}
}

QString MainWindow::backupFileBaseName()
{
	QDateTime currentTime = QDateTime::currentDateTime();
	// Not the app's name: these are backups of the Signet itself, and the
	// same name as before keeps old and new ones sorted together.
	return "signet-" +
	       QString::number(currentTime.date().year()) + "-" +
	       QString("%1").arg(QString::number(currentTime.date().month()), 2, '0') + "-" +
	       QString("%1").arg(QString::number(currentTime.date().day()), 2, '0');
}

QString MainWindow::backupSuffix()
{
	if (m_deviceType == SIGNETDEV_DEVICE_HC) {
		return QString(SIGNET_HC_BACKUP_EXTENSION);
	} else {
		return QString(SIGNET_BACKUP_EXTENSION);
	}
}

QString MainWindow::backupFilter()
{
	return "*." + backupSuffix();
}

void MainWindow::loadSettings()
{
	// Settings from before 1.0 Beta 3 may still be in the per-user folder.
	AppDirs::moveOldSettings();
	QString folderProblem = AppDirs::folderProblem();
	if (!folderProblem.isEmpty()) {
		QMessageBox box(QMessageBox::Warning, "Settings", "Signet Vibe can\u2019t save its settings here",
				QMessageBox::Ok, this);
		box.setInformativeText(folderProblem + " Until then, changes to Settings last only until Signet Vibe closes.");
		box.exec();
	}

	QFile configFile(AppDirs::configFile());
	bool newInstall = !configFile.exists();
	QJsonDocument doc;
	if (configFile.open(QFile::ReadOnly)) {
		doc = QJsonDocument::fromJson(configFile.readAll());
		configFile.close();
	}
	QJsonObject obj = doc.object();

	// Automatic backups were taken out in 1.0 Beta 1. Their old settings
	// (localBackups, removableBackups and so on) are ignored, and dropped
	// the next time the settings are saved.
	QJsonValue localBackupPath = obj.value("localBackupPath");
	if (localBackupPath.isString()) {
		m_settings.localBackupPath = localBackupPath.toString();
	} else {
		m_settings.localBackupPath = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + "/SignetBackups";
	}
	QJsonValue lastBackup = obj.value("lastBackup");
	m_settings.lastBackup = lastBackup.isString() ?
		QDateTime::fromString(lastBackup.toString(), Qt::ISODate) : QDateTime();
	m_settings.lastBackupFile = obj.value("lastBackupFile").toString();

	QJsonValue autoLockMinutes = obj.value("autoLockMinutes");
	if (autoLockMinutes.isDouble()) {
		m_settings.autoLockMinutes = qBound(0, autoLockMinutes.toInt(), 240);
	} else {
		m_settings.autoLockMinutes = 10;
	}

	QJsonValue challengeRefreshDays = obj.value("challengeRefreshDays");
	if (challengeRefreshDays.isDouble()) {
		m_settings.challengeRefreshDays = qBound(0, challengeRefreshDays.toInt(), 365);
	} else {
		m_settings.challengeRefreshDays = 30;
	}
	QJsonValue lastChallengeRefresh = obj.value("lastChallengeRefresh");
	m_settings.lastChallengeRefresh = lastChallengeRefresh.isString() ?
		QDateTime::fromString(lastChallengeRefresh.toString(), Qt::ISODate) : QDateTime();

#ifdef Q_OS_MACOS
	m_settings.minimizeToTray = false;
#else
	QJsonValue minimizeToTray = obj.value("minimizeToTray");
	if (minimizeToTray.isBool()) {
		m_settings.minimizeToTray = minimizeToTray.toBool();
	} else {
		m_settings.minimizeToTray = false;
	}
#endif

	QJsonValue activeKeyboardLayout = obj.value("activeKeyboardLayout");
	if (activeKeyboardLayout.isString()) {
		m_settings.activeKeyboardLayout = activeKeyboardLayout.toString();
	} else {
		m_settings.activeKeyboardLayout = "";
	}

	QJsonValue windowGeometry = obj.value("windowGeometry");
	if (windowGeometry.isString()) {
		m_settings.windowGeometry = QByteArray::fromBase64(windowGeometry.toString().toLatin1());
	}

	QJsonValue sidebarWidth = obj.value("sidebarWidth");
	m_settings.sidebarWidth = sidebarWidth.isDouble() ? qBound(248, sidebarWidth.toInt(), 360) : 248;
	QJsonValue accentColor = obj.value("accentColor");
	m_settings.accentColor = accentColor.isString() ? accentColor.toString() : QString();
	if (!QColor(m_settings.accentColor).isValid()) {
		// Never picked. Before 1.0 Beta 9 the default was brass, so an
		// install from then keeps it; only new ones start with green.
		m_settings.accentColor = newInstall ? Theme::accentChoices().first().name() : QString("#e3b65c");
	}
	Theme::setAccent(QColor(m_settings.accentColor));
	QJsonValue theme = obj.value("theme");
	m_settings.theme = Theme::modeName(Theme::modeFromName(theme.toString()));
	Theme::setMode(Theme::modeFromName(m_settings.theme));
	QJsonValue compactList = obj.value("compactList");
	m_settings.compactList = compactList.isBool() && compactList.toBool();
	m_settings.knownSignets = UnlockMemory::fromJson(obj.value("knownSignets").toArray());
	m_settings.backupSeal = BackupSeal::Padlock();
	m_settings.backupSealDamaged = QJsonObject();
	QJsonObject seal = obj.value("sealBackups").toObject();
	if (!seal.isEmpty()) {
		BackupSeal::Padlock p;
		QString mode = seal.value("mode").toString();
		p.mode = mode == "yubikey" ? BackupSeal::MODE_YUBIKEY :
			 mode == "code" ? BackupSeal::MODE_CODE : BackupSeal::MODE_OFF;
		p.publicKey = QByteArray::fromBase64(seal.value("padlock").toString().toLatin1());
		p.sealSalt = QByteArray::fromBase64(seal.value("sealSalt").toString().toLatin1());
		p.slot = seal.value("slot").toInt();
		p.padMode = seal.value("padMode").toInt();
		bool ok = BackupSeal::usable(p.publicKey) &&
			  (p.mode == BackupSeal::MODE_CODE ||
			   (p.mode == BackupSeal::MODE_YUBIKEY && p.sealSalt.size() == BackupSeal::SEAL_SALT_SIZE &&
			    (p.slot == 1 || p.slot == 2) &&
			    (p.padMode == HwKey::PAD_VARIABLE || p.padMode == HwKey::PAD_FIXED64)));
		if (ok) {
			m_settings.backupSeal = p;
		} else {
			// Damaged: say so rather than quietly making unsealed backups.
			m_settings.backupSealDamaged = seal;
		}
	}
	m_settings.pinnedEntries.clear();
	QJsonValue pinnedEntries = obj.value("pinnedEntries");
	if (pinnedEntries.isArray()) {
		for (QJsonValue v : pinnedEntries.toArray()) {
			if (v.isDouble()) {
				m_settings.pinnedEntries.append(v.toInt());
			}
		}
	}

	QJsonValue keyboardLayoutsV = obj.value("keyboardLayouts");
	if (keyboardLayoutsV.isObject()) {
		QJsonObject keyboardLayouts = keyboardLayoutsV.toObject();
		for (QJsonObject::iterator layoutIter = keyboardLayouts.begin();
			 layoutIter != keyboardLayouts.end();
			 layoutIter++) {

			if (!(*layoutIter).isArray())
				continue;
			keyboardLayout layout;

			QJsonArray layoutA = (*layoutIter).toArray();
			QString name = layoutIter.key();
			for (auto entryV : layoutA) {
				if (!entryV.isArray())
					continue;

				QJsonArray entry = entryV.toArray();
				if (entry.size() != 3 && entry.size() != 5)
					continue;
				if (!entry.first().isString())
					continue;

				QString keyS = entry.first().toString();
				if (keyS.size() != 1)
					continue;
				// Start from all zeros so fields not set below aren't random.
				signetdev_key key = {};
				key.key = keyS.at(0).unicode();

				int codes[4];
				bool numeric = true;
				for (int i = 1; i < entry.size(); i++) {
					if (!entry.at(i).isDouble()) {
						numeric = false;
					}
					codes[i - 1] = entry.at(i).toInt();
				}
				if (!numeric)
					continue;
				if (entry.size() == 3) {
					key.phy_key[0].scancode = codes[0];
					key.phy_key[0].modifier = codes[1];
				} else if (entry.size() == 5) {
					key.phy_key[0].scancode = codes[0];
					key.phy_key[0].modifier = codes[1];
					key.phy_key[1].scancode = codes[2];
					key.phy_key[1].modifier = codes[3];
				}
				layout.append(key);
				m_settings.keyboardLayouts.insert(name, layout);
			}
		}
	} else {
		m_settings.keyboardLayouts.clear();
	}

	auto iter = m_settings.keyboardLayouts.find(m_settings.activeKeyboardLayout);
	if (iter != m_settings.keyboardLayouts.end()) {
		auto keyboardLayout = *iter;
		::signetdev_set_keymap(keyboardLayout.data(), keyboardLayout.size());
	}

	// The first start, unless the settings can't be saved (it would ask
	// at every start then).
	bool firstRun = !configFile.exists() && folderProblem.isEmpty();
	if (firstRun) {
		QMessageBox *box = new QMessageBox(QMessageBox::Information, "Set up Signet Vibe",
						   "Set up Signet Vibe on this computer?", QMessageBox::Yes | QMessageBox::No,
						   this);
		box->setInformativeText("Check the keyboard layout. Until then, the Signet types as if this "
					"computer had an English (US) keyboard. You can also do this later in Settings.");
		box->button(QMessageBox::Yes)->setText("Set up now");
		box->button(QMessageBox::No)->setText("Later");
		box->setDefaultButton(QMessageBox::Yes);
		int rc = box->exec();
		box->deleteLater();
		if (rc == QMessageBox::Yes) {
			SettingsWindow *config = new SettingsWindow(this, true);
			config->exec();
			config->deleteLater();
		}
		saveSettings();
	}

	// The first start already asked about the keyboard layout.
	QLocale inputLocale = QApplication::inputMethod()->locale();
	if (!firstRun && (inputLocale.language() != QLocale::English ||
		 inputLocale.country() != QLocale::UnitedStates)
		&& inputLocale != QLocale::c() &&
		!m_settings.keyboardLayouts.size()) {
		QMessageBox *box = new QMessageBox(QMessageBox::Information, "Keyboard layout",
						   "Set up the keyboard layout?", QMessageBox::Yes | QMessageBox::No,
						   this);
		box->setInformativeText("This computer seems to use a keyboard layout other than English (US). "
					"Until you set it up, the Signet may type some characters wrong.");
		box->button(QMessageBox::Yes)->setText("Set up");
		box->button(QMessageBox::No)->setText("Not now");
		box->setDefaultButton(QMessageBox::Yes);
		connect(box, SIGNAL(finished(int)), this, SLOT(keyboardLayoutNotConfiguredDialogFinished(int)));
		box->setWindowModality(Qt::WindowModal);
		box->setAttribute(Qt::WA_DeleteOnClose);
		box->show();
	}
}

void MainWindow::keyboardLayoutNotConfiguredDialogFinished(int rc)
{
	if (rc == QMessageBox::Yes) {
		QVector<struct signetdev_key> currentLayout;

		int n_keys;
		const signetdev_key *keymap = ::signetdev_get_keymap(&n_keys);
		for (int i = 0; i < n_keys; i++) {
			currentLayout.append(keymap[i]);
		}

		m_keyboardLayoutTester = new KeyboardLayoutTester(currentLayout, this);
		connect(m_keyboardLayoutTester, SIGNAL(closing(bool)),
			this, SLOT(keyboardLayoutTesterClosing(bool)));
		connect(m_keyboardLayoutTester, SIGNAL(applyChanges()),
			this, SLOT(applyKeyboardLayoutChanges()));
		m_keyboardLayoutTester->setWindowModality(Qt::WindowModal);
		m_keyboardLayoutTester->show();
	}
}

void MainWindow::applyKeyboardLayoutChanges()
{
	auto keyboardLayout = m_keyboardLayoutTester->getLayout();
	::signetdev_set_keymap(keyboardLayout.data(), keyboardLayout.size());
	m_settings.activeKeyboardLayout = QString("current");
	m_settings.keyboardLayouts.insert("current", keyboardLayout);
	saveSettings();
}

void MainWindow::keyboardLayoutTesterClosing(bool applyChanges)
{
	if (applyChanges) {
		applyKeyboardLayoutChanges();
	}
	m_keyboardLayoutTester->deleteLater();
}

void MainWindow::setCentralStack(QWidget *w)
{
	QStackedWidget *stack = new QStackedWidget();
	stack->addWidget(centered(w));
	setCentralWidget(stack);
}

void MainWindow::setCentralPage(QWidget *w)
{
	QStackedWidget *stack = new QStackedWidget();
	stack->addWidget(w);
	setCentralWidget(stack);
#ifndef Q_OS_MACOS
	// Windows and Linux have no menu bar: the locked pages carry what it
	// had in their top right corner.
	if (UnlockPage *page = qobject_cast<UnlockPage *>(w)) {
		page->setCorner(makeLockedCorner());
		updateLockedCorner();
	}
#endif
}

QWidget *MainWindow::makeLockedCorner()
{
	QWidget *corner = new QWidget();
	QHBoxLayout *row = new QHBoxLayout(corner);
	row->setContentsMargins(0, 0, 0, 0);
	row->setSpacing(Theme::px(4));
	auto cornerButton = [row](const QString &text, const QString &icon) {
		ThemeButton *b = new ThemeButton(text, ThemeButton::Plain);
		b->setIconName(icon);
		b->setMetrics(34, 9, 13, 12);
		b->setFocusPolicy(Qt::TabFocus);
		row->addWidget(b);
		return b;
	};
	m_cornerDevice = cornerButton("Signet", "device");
	m_cornerDevice->setTrailingIcon("chevron");
	m_cornerDevice->setAccessibleName("Signet menu");
	connect(m_cornerDevice, &QAbstractButton::clicked, this, &MainWindow::showLockedDeviceMenu);
	m_cornerSettings = cornerButton("Settings", "settings");
	connect(m_cornerSettings, SIGNAL(clicked()), this, SLOT(openSettingsUi()));
	ThemeButton *about = cornerButton("About", "info");
	about->setAccessibleName("About Signet Vibe");
	connect(about, SIGNAL(clicked()), this, SLOT(aboutUi()));
	return corner;
}

QList<QAction *> MainWindow::lockedDeviceActions() const
{
	QList<QAction *> actions;
	if (!m_deviceMenu->isEnabled()) {
		return actions;
	}
	for (QAction *a : m_deviceMenu->actions()) {
		// Lock is for the unlocked window, where it's in the sidebar.
		if (a != m_logoutAction && a->isVisible() && !a->isSeparator()) {
			actions.append(a);
		}
	}
	return actions;
}

void MainWindow::updateLockedCorner()
{
	if (m_cornerSettings) {
		m_cornerSettings->setEnabled(m_fileMenu->isEnabled());
	}
}

void MainWindow::showLockedDeviceMenu()
{
	if (!m_cornerDevice) {
		return;
	}
	QMenu *menu = new QMenu(this);
	menu->setAttribute(Qt::WA_DeleteOnClose);
	QList<QAction *> actions = lockedDeviceActions();
	for (QAction *a : actions) {
		menu->addAction(a);
	}
	if (!actions.isEmpty()) {
		menu->addSeparator();
	}
	// Closing the window only hides it in the tray; Exit closes the app
	// completely, the same as Ctrl Q. The menu is always there, so the
	// app can be closed from every locked page.
	QAction *exitAction = menu->addAction("Exit\t" + QKeySequence(Qt::CTRL | Qt::Key_Q).toString(QKeySequence::NativeText));
	exitAction->setToolTip("Closes the app completely, tray icon included");
	connect(exitAction, &QAction::triggered, this, &MainWindow::quit);
	QPoint below = m_cornerDevice->mapToGlobal(QPoint(0, m_cornerDevice->height() + Theme::px(4)));
	menu->popup(below);
}

QStringList MainWindow::unlockStepsForDevice() const
{
	HwKey::ScryptParams scrypt;
	HwKey::Config cfg;
	QStringList steps;
	steps << "Password";
	if (HwKey::parseHashfn(SignetApplication::get()->getHashfn(), scrypt, cfg) && cfg.required) {
		steps << "YubiKey";
	}
	steps << "Signet button";
	return steps;
}

void MainWindow::openAccountsNow()
{
	m_openAccountsTimer.stop();
	if (!m_loggedInStack || !m_loadingPage) {
		return;
	}
	QWidget *page = m_loadingPage;
	m_loadingPage = nullptr;
	if (m_deviceState == SignetApplication::STATE_LOGGED_IN) {
		m_loggedInStack->setCurrentIndex(0);
	}
	m_loggedInStack->removeWidget(page);
	page->deleteLater();
}

void MainWindow::enterDeviceState(int state)
{
	if (state == m_deviceState && (state != SignetApplication::STATE_LOGGED_OUT))
		return;
	switch (m_deviceState) {
	case SignetApplication::STATE_LOGGED_IN:
		break;
	case SignetApplication::STATE_BACKING_UP:
	case SignetApplication::STATE_EXPORTING:
		m_backupProgress = nullptr;
		if (m_loggedInWidget) {
			m_loggedInWidget->devicePage()->finishWork();
		}
		break;
	case SignetApplication::STATE_LOGGED_IN_LOADING_ACCOUNTS:
		if (state == SignetApplication::STATE_LOGGED_IN && m_loadingPage) {
			// "Your vault is open" for a moment, then the accounts.
			int count = m_loggedInWidget ? m_loggedInWidget->entryCount() : 0;
			m_loadingPage->setTitle("Your vault is open");
			m_loadingPage->setText(QString("%1 %2 read from your Signet.")
					       .arg(count).arg(count == 1 ? "entry" : "entries"));
			m_loadingPage->setSteps(m_unlockSteps, m_unlockSteps.size());
			LinkButton *go = m_loadingPage->addLink("Opening your accounts\u2026");
			go->setSoft(true);
			go->setToolTip("Open them now");
			connect(go, SIGNAL(clicked()), this, SLOT(openAccountsNow()));
			m_openAccountsTimer.start();
		} else {
			openAccountsNow();
		}
		break;
	case SignetApplication::STATE_CONNECTING:
		m_connectingTimer.stop();
		m_connectingPage = nullptr;
		break;
	default:
		break;
	}

	m_deviceState = static_cast<enum SignetApplication::device_state>(state);
	restartAutoLockTimer();

	switch (m_deviceState) {
	case SignetApplication::STATE_DISCONNECTING: {
		m_loggedIn = false;
		setCentralPage(new UnlockStatusPage(UnlockArt::Signet, "Locking your Signet",
						    "Disconnecting from it. One moment."));
	}
	break;
	case SignetApplication::STATE_DISCONNECTED: {
		m_loggedIn = false;
		// Shown for a moment while the app closes.
		setCentralPage(new UnlockStatusPage(UnlockArt::Signet, "Your Signet is locked", "Closing Signet Vibe."));
	}
	break;
	case SignetApplication::STATE_CONNECTING: {
		m_loggedIn = false;
		m_connectingPage = new UnlockStatusPage(UnlockArt::NoDevice, "Looking for your Signet", "One moment.");
		if (m_wasConnected) {
			connectingTimer();
			m_wasConnected = false;
		} else {
			m_connectingTimer.setSingleShot(true);
			m_connectingTimer.setInterval(2000);
			m_connectingTimer.start();
		}
		m_deviceMenu->setDisabled(true);
		m_fileMenu->setDisabled(false);
		setCentralPage(m_connectingPage);
	}
	break;
	case SignetApplication::STATE_STARTING_DEVICE: {
		m_loggedIn = false;
		m_deviceMenu->setDisabled(true);
		m_fileMenu->setDisabled(false);
		setCentralPage(new UnlockStatusPage(UnlockArt::Signet, "Connecting to your Signet", "One moment."));
	}
	break;
	case SignetApplication::STATE_RESET:
		m_loggedIn = false;
		break;
	case SignetApplication::STATE_WIPING: {
		m_loggedIn = false;
		UnlockStatusPage *page = new UnlockStatusPage(UnlockArt::Signet, "Wiping your Signet",
							      "Everything on it is being erased. Keep it plugged in "
							      "until this finishes.");
		m_wipingWidget = page;
		m_wipeProgress = page->addProgress();
		m_deviceMenu->setDisabled(true);
		m_fileMenu->setDisabled(true);
		setCentralPage(page);
		::signetdev_get_progress(nullptr, &m_signetdevCmdToken, 0, DS_WIPING);
	}
	break;
	case SignetApplication::STATE_LOGGED_IN_LOADING_ACCOUNTS: {
		m_loggedIn = true;
		m_deviceMenu->setDisabled(true);
		m_fileMenu->setDisabled(true);
		if (m_unlockSteps.isEmpty()) {
			m_unlockSteps = unlockStepsForDevice();
		}
		m_loadingPage = new UnlockStatusPage(UnlockArt::Signet, "Opening your vault",
						     "Reading entries from your Signet.");
		m_loadingPage->setSteps(m_unlockSteps, m_unlockSteps.size());
		UnlockProgress *loading_progress = m_loadingPage->addProgress();
		QPointer<UnlockStatusPage> loadingPage = m_loadingPage;
		connect(loading_progress, &QProgressBar::valueChanged, loading_progress, [loadingPage, loading_progress](int value) {
			if (loadingPage && loading_progress->maximum() > 1) {
				loadingPage->setText(QString("Reading entries from your Signet: %1 of %2.")
						     .arg(value).arg(loading_progress->maximum()));
			}
		});

		m_loggedInWidget = new LoggedInWidget(loading_progress, this);
		connect(m_loggedInWidget, SIGNAL(abort()), this, SLOT(abort()));
		connect(m_loggedInWidget, SIGNAL(enterDeviceState(int)),
			this, SLOT(enterDeviceState(int)));
		connect(SignetApplication::get(), SIGNAL(signetdevEvent(int)), m_loggedInWidget, SLOT(signetDevEvent(int)));
		connect(m_loggedInWidget, SIGNAL(background()), this, SLOT(background()));
		connect(m_loggedInWidget, SIGNAL(lockRequested()), this, SLOT(logoutUi()));
		connect(m_loggedInWidget, SIGNAL(lockAndExitRequested()), this, SLOT(quit()));
		DevicePage *device = m_loggedInWidget->devicePage();
		connect(device, SIGNAL(backupNow()), this, SLOT(backupNowUi()));
		connect(device, SIGNAL(restore()), this, SLOT(restoreDeviceUi()));
		connect(device, SIGNAL(changePassword()), this, SLOT(changePasswordUi()));
		connect(device, SIGNAL(manageYubiKey()), this, SLOT(hardwareKeyUi()));
		connect(device, SIGNAL(sealBackups()), this, SLOT(sealBackupsUi()));
		// The YubiKey window opens on Refresh the challenge.
		connect(device, SIGNAL(refreshChallenge()), this, SLOT(hardwareKeyUi()));
		connect(device, SIGNAL(challengeDaysChanged(int)), this, SLOT(setChallengeRefreshDays(int)));
		connect(device, SIGNAL(importKeePass()), this, SLOT(importKeePassUI()));
#ifdef Q_OS_UNIX
		connect(device, SIGNAL(importPass()), this, SLOT(importPassUI()));
#endif
		connect(device, SIGNAL(importCSV()), this, SLOT(importCSVUI()));
		connect(device, SIGNAL(exportCSV()), this, SLOT(exportCSVUi()));
		connect(device, SIGNAL(passwordSlots()), this, SLOT(passwordSlotsUi()));
		connect(device, SIGNAL(resetRequested()), this, SLOT(eraseDeviceUi()));
		connect(device, SIGNAL(wipeRequested()), this, SLOT(wipeDeviceUi()));
		connect(m_loggedInWidget, SIGNAL(aboutRequested()), this, SLOT(aboutUi()));

		m_loggedInStack = new QStackedWidget();
		m_loggedInStack->addWidget(m_loggedInWidget);
		m_loggedInStack->addWidget(m_loadingPage);
		m_loggedInStack->setCurrentIndex(1);
		setCentralWidget(m_loggedInStack);
	}
	break;
	case SignetApplication::STATE_BACKING_UP: {
		// Shown in Device and backups, under Back up now.
		m_loggedIn = true;
		m_deviceMenu->setDisabled(true);
		m_fileMenu->setDisabled(true);
		m_loggedInWidget->showDevicePage();
		m_backupProgress = m_loggedInWidget->devicePage()->startWork(DevicePage::Backup, "Backing up",
			QString(m_backupSealing ? "Saving a sealed backup to " : "Saving to ") + m_backupWhere +
			". Keep the Signet plugged in.");
	}
	break;
	case SignetApplication::STATE_EXPORTING: {
		m_loggedIn = true;
		m_deviceMenu->setDisabled(true);
		m_fileMenu->setDisabled(true);
		m_loggedInWidget->showDevicePage();
		m_backupProgress = m_loggedInWidget->devicePage()->startWork(DevicePage::Export, "Exporting",
			"Writing " + QFileInfo(m_exportFileName).fileName() + ". Keep the Signet plugged in.");
	}
	break;
	case SignetApplication::STATE_RESTORING: {
		m_loggedIn = false;
		UnlockStatusPage *page = new UnlockStatusPage(UnlockArt::Signet, "Restoring your Signet",
							      "Writing your backup to it. Keep it plugged in until "
							      "this finishes.");
		m_restoreWidget = page;
		m_restoreProgress = page->addProgress();
		m_deviceMenu->setDisabled(true);
		m_fileMenu->setDisabled(true);
		setCentralPage(page);
	}
	break;
	case SignetApplication::STATE_BOOTLOADER: {
		m_loggedIn = false;
		m_deviceMenu->setDisabled(true);
		m_fileMenu->setDisabled(false);
		setCentralPage(new UnlockStatusPage(UnlockArt::SignetAlert, "Your Signet is in firmware update mode",
						    "A firmware update was started but not finished. Signet Vibe "
						    "can\u2019t update firmware. To finish it, use the "
						    "original Signet app (version 0.9.17.1)."));
	} break;
	case SignetApplication::STATE_UNINITIALIZED: {
		m_loggedIn = false;
		m_deviceMenu->setDisabled(false);
		m_fileMenu->setDisabled(false);

		if (m_backupRestoreSupported) {
			m_restoreAction->setVisible(true);
		}
		m_eraseDeviceAction->setVisible(true);
		m_eraseDeviceAction->setText("Set it up as new\u2026");

		m_logoutAction->setDisabled(true);
		m_backupAction->setVisible(false);
		if (uninitializedWipeSupported()) {
			m_wipeDeviceAction->setVisible(true);
		} else {
			m_wipeDeviceAction->setVisible(false);
		}

		m_changePasswordAction->setVisible(false);

		m_hardwareKeyAction->setVisible(false);
		m_passwordSlots->setVisible(false);

		UnlockStatusPage *page = m_justWiped ?
			new UnlockStatusPage(UnlockArt::Signet, "Your Signet is now empty",
					     "To use it again, set it up with a new master password, or fill it "
					     "from one of your backups.") :
			new UnlockStatusPage(UnlockArt::Signet, "Set up your Signet",
					     "This Signet is new or was reset, so it holds nothing yet. "
					     "Set it up with a master password, or fill it from a backup file.");
		m_justWiped = false;
		ThemeButton *init_button = page->addButton("Set it up as new", true);
		ThemeButton *restore_button = page->addButton("Restore from a backup file", false);
		connect(init_button, SIGNAL(clicked()), this, SLOT(eraseDeviceUi()));
		connect(restore_button, SIGNAL(clicked()), this, SLOT(restoreDeviceUi()));
		m_uninitPrompt = page;
		setCentralPage(page);
	}
	break;
	case SignetApplication::STATE_LOGGED_OUT: {
		SafeActions::clearClipboard();
		m_loggedIn = false;
		m_deviceMenu->setDisabled(false);
		m_fileMenu->setDisabled(false);
		int fwMaj, fwMin, fwStep;
		SignetApplication::get()->getConnectedFirmwareVersion(fwMaj, fwMin, fwStep);

		if ((m_deviceType == SIGNETDEV_DEVICE_ORIGINAL) && fwMaj == 1 && fwMin == 2 && fwStep == 1) {
			//Version 1.2.1 has a glitch that causes a lockup when starting
			// a restore from the logged out state
			m_restoreAction->setVisible(false);
		} else if (m_backupRestoreSupported) {
			m_restoreAction->setVisible(true);
		}
		m_wipeDeviceAction->setVisible(true);
		m_changePasswordAction->setVisible(true);
		m_hardwareKeyAction->setVisible(true);
		m_eraseDeviceAction->setVisible(true);
		m_eraseDeviceAction->setText("Reset\u2026");
		m_passwordSlots->setVisible(false);
		m_backupAction->setVisible(false);
		m_logoutAction->setDisabled(true);

		LoginWindow *login_window = new LoginWindow(this);
		connect(login_window, SIGNAL(enterDeviceState(int)),
			this, SLOT(enterDeviceState(int)));
		connect(login_window, SIGNAL(abort()), this, SLOT(abort()));
		m_unlockSteps.clear();
		m_loginWindow = login_window;
		setCentralPage(login_window);
	}
	break;
	case SignetApplication::STATE_LOGGED_IN: {
		m_loggedIn = true;
		m_logoutAction->setDisabled(false);
		m_deviceMenu->setDisabled(false);
		m_fileMenu->setDisabled(false);
		m_restoreAction->setVisible(false);
		m_wipeDeviceAction->setVisible(false);
		m_eraseDeviceAction->setVisible(false);
		if (!m_loadingPage) {
			m_loggedInStack->setCurrentIndex(0);
		}

		if (m_backupRestoreSupported) {
			m_backupAction->setVisible(true);
		}
		if (!m_refreshLoginKey.isEmpty() && !m_challengeRefresh) {
			QTimer::singleShot(0, this, SLOT(startChallengeRefresh()));
		}
		{
			// Start counting from the first YubiKey unlock on this computer.
			HwKey::ScryptParams sp;
			HwKey::Config cfg;
			if (!m_settings.lastChallengeRefresh.isValid() &&
			    HwKey::parseHashfn(SignetApplication::get()->getHashfn(), sp, cfg) && cfg.required) {
				noteChallengeRefreshed();
			}
		}
		m_changePasswordAction->setVisible(true);
		m_hardwareKeyAction->setVisible(true);
		SignetApplication *app = SignetApplication::get();
		int major;
		int minor;
		int step;
		app->getConnectedFirmwareVersion(major, minor, step);
		if (m_deviceType == SIGNETDEV_DEVICE_ORIGINAL && major == 1 && ((minor > 3) || (minor == 3 && step >= 2))) {
			m_passwordSlots->setVisible(true);
		}
	}
	break;
	default:
		break;
	}

	if (m_deviceState != SignetApplication::STATE_LOGGED_IN &&
	    m_deviceState != SignetApplication::STATE_LOGGED_IN_LOADING_ACCOUNTS) {
		// Logged out, locked or unplugged: drop the pending refresh.
		clearPendingChallengeRefresh();
		if (m_challengeRefresh && m_deviceState != SignetApplication::STATE_BACKING_UP) {
			m_challengeRefresh->deleteLater();
			m_challengeRefresh = nullptr;
		}
	}

	bool fileActionsEnabled = (m_deviceState == SignetApplication::STATE_LOGGED_IN);
	m_exportMenu->menuAction()->setVisible(fileActionsEnabled);
	// Settings works locked too, in a window of its own.
	m_settingsAction->setVisible(m_deviceState != SignetApplication::STATE_BOOTLOADER);
	m_importMenu->setDisabled(m_deviceState == SignetApplication::STATE_BOOTLOADER);
	m_importKeePassAction->setEnabled(fileActionsEnabled);
#ifdef Q_OS_UNIX
	m_importPassAction->setEnabled(fileActionsEnabled && m_passDatabaseFound);
#endif
	m_importCSVAction->setEnabled(fileActionsEnabled);
	updateMenuBar();

	if (m_confirm) {
		switch (m_deviceState) {
		case SignetApplication::STATE_LOGGED_IN:
		case SignetApplication::STATE_LOGGED_OUT:
		case SignetApplication::STATE_UNINITIALIZED:
			// Still over everything else, even a new page.
			if (centralWidget()) {
				centralWidget()->setEnabled(false);
			}
			m_confirm->setLastBackup(lastBackup(), m_deviceState == SignetApplication::STATE_LOGGED_IN &&
						 m_backupRestoreSupported);
			m_confirm->raise();
			break;
		default:
			// Unplugged, or busy with something else.
			m_pendingOp = OpNone;
			closeConfirm();
			if (m_restoreFile && m_deviceState != SignetApplication::STATE_RESTORING) {
				m_restoreFile->close();
				delete m_restoreFile;
				m_restoreFile = nullptr;
			}
			break;
		}
	}
}

void MainWindow::openSettingsUi()
{
	// Unlocked, Settings is a page in the window. The dialog is still
	// what you get from the menu while the Signet is locked.
	if (m_loggedIn && m_loggedInWidget) {
		m_loggedInWidget->showSettingsPage();
		return;
	}
	// Locked, or before the Signet is plugged in: the same page, in a
	// window of its own.
	if (m_settingsWindow) {
		m_settingsWindow->raise();
		m_settingsWindow->activateWindow();
		return;
	}
	m_settingsWindow = new SettingsWindow(this);
	m_settingsWindow->setWindowModality(Qt::WindowModal);
	m_settingsWindow->setAttribute(Qt::WA_DeleteOnClose);
	connect(m_settingsWindow, SIGNAL(finished(int)), this, SLOT(settingDialogFinished(int)));
	m_settingsWindow->show();
}

void MainWindow::settingDialogFinished(int rc)
{
	Q_UNUSED(rc);
	// Every change was saved as it was made; this is for the timer.
	saveSettings();
	restartAutoLockTimer();
	refreshDevicePage();
}

void MainWindow::eraseDeviceUi()
{
	if (m_deviceState == SignetApplication::STATE_UNINITIALIZED) {
		// Nothing on it to lose.
		resetDeviceUi();
	} else {
		showConfirm(DeviceConfirm::Reset);
	}
}

void MainWindow::resetDeviceUi()
{
	ResetDevice *rd = new ResetDevice(m_deviceState != SignetApplication::STATE_UNINITIALIZED, this);
	connect(rd, SIGNAL(enterDeviceState(int)),
		this, SLOT(enterDeviceState(int)));
	connect(rd, SIGNAL(abort()), this, SLOT(abort()));
	connect(rd, SIGNAL(finished(int)), rd, SLOT(deleteLater()));
	rd->show();
}

void MainWindow::abort()
{
	QMessageBox *box = SignetApplication::messageBox(QMessageBox::Critical, "Signet Vibe", "Something went wrong with the Signet",
							  "It stopped answering as expected, so Signet Vibe will close. Unplug the Signet, plug it back in, and open Signet Vibe again.", this);
	box->button(QMessageBox::Ok)->setText("Close Signet Vibe");
	connect(box, SIGNAL(finished(int)), this, SLOT(quit()));
}

void MainWindow::connectingTimer()
{
	if (!m_connectingPage) {
		return;
	}
	m_connectingPage->setTitle("Plug in your Signet");
	m_connectingPage->setText("Connect it to a USB port on this computer. Signet Vibe notices it by itself, "
				  "so there is nothing to click.");
	m_connectingPage->setNote("Works with every Signet model.");
	m_connectingPage->setFooter(UnlockPage::footerText(m_settings.autoLockMinutes));
}

void MainWindow::resetTimer()
{
	m_resetTimer.stop();
	enterDeviceState(SignetApplication::STATE_CONNECTING);
	m_wasConnected = false;
	m_deviceType = ::signetdev_open_connection();
	SignetApplication::get()->setDeviceType(m_deviceType);
	if (m_deviceType != SIGNETDEV_DEVICE_NONE) {
		::signetdev_startup(nullptr, &m_signetdevCmdToken);
	}
}

ButtonWaitWidget * MainWindow::beginButtonWait(QString action, bool longPress)
{
	if (m_buttonWaitWidget) {
		return m_buttonWaitWidget;
	}
	if (m_loggedIn && m_loggedInWidget) {
		if (m_pendingActivity >= 0) {
			// A backup or an export: shown in Device and backups.
			DevicePage::Activity activity = static_cast<DevicePage::Activity>(m_pendingActivity);
			QString text = (activity == DevicePage::Backup) ?
				"Keep holding for about 2 seconds. The app tells you when to let go." :
				"Keep holding for about 2 seconds to export your entries. The app tells you when to let go.";
			m_buttonWaitWidget = m_loggedInWidget->devicePage()->beginWait(activity, action, longPress, text);
			m_waitHost = WaitDevicePage;
		} else {
			m_buttonWaitWidget = m_loggedInWidget->beginButtonWait(action, longPress);
			m_waitHost = WaitLoggedIn;
		}
	} else if (m_confirm) {
		// Wiping or restoring: the press is part of the confirmation.
		m_buttonWaitWidget = m_confirm->beginWait(action, longPress);
		m_waitHost = WaitConfirm;
	} else {
		QStackedWidget *stack = static_cast<QStackedWidget *>(centralWidget());
		if (m_loginWindow && m_loginWindow->isUnlocking() && stack->currentWidget() == m_loginWindow) {
			// Unlocking: the press is one of the steps in the card.
			m_buttonWaitWidget = m_loginWindow->beginButtonWait(action, longPress);
			m_waitHost = WaitLogin;
		} else {
			ButtonWaitPage *page = new ButtonWaitPage(action, longPress);
			m_buttonWaitWidget = page->wait();
			m_buttonWaitPage = page;
			int index = stack->addWidget(m_buttonWaitPage);
			stack->setCurrentIndex(index);
			m_waitHost = WaitPage;
		}
	}
	connect(m_buttonWaitWidget, SIGNAL(timeout()), this, SLOT(buttonWaitTimeout()));
	connect(m_buttonWaitWidget, SIGNAL(canceled()), this, SLOT(buttonWaitCancel()));
	return m_buttonWaitWidget;
}

void MainWindow::endButtonWait()
{
	WaitHost host = m_waitHost;
	m_waitHost = WaitNone;
	if (!m_buttonWaitWidget) {
		return;
	}
	switch (host) {
	case WaitLoggedIn:
		if (m_loggedInWidget) {
			m_loggedInWidget->endButtonWait();
		}
		break;
	case WaitDevicePage:
		if (m_loggedInWidget) {
			m_loggedInWidget->devicePage()->endWait();
		}
		break;
	case WaitLogin:
		if (m_loginWindow) {
			m_loginWindow->endButtonWait();
		}
		break;
	case WaitConfirm:
		if (m_confirm) {
			m_confirm->endWait();
		}
		closeConfirm();
		break;
	case WaitPage: {
		QStackedWidget *stack = qobject_cast<QStackedWidget *>(centralWidget());
		if (m_buttonWaitPage) {
			if (stack) {
				stack->removeWidget(m_buttonWaitPage);
			}
			m_buttonWaitPage->deleteLater();
			m_buttonWaitPage = nullptr;
		}
	}
	break;
	case WaitNone:
		break;
	}
	if (m_buttonWaitWidget && host != WaitLoggedIn && host != WaitPage) {
		m_buttonWaitWidget->deleteLater();
	}
	m_buttonWaitWidget = nullptr;
}

void MainWindow::wipeDeviceUi()
{
	if (m_deviceState == SignetApplication::STATE_UNINITIALIZED) {
		// Already empty: wiping it again only needs the press.
		beginButtonWait("wipe your Signet", true);
		::signetdev_wipe(nullptr, &m_signetdevCmdToken);
		return;
	}
	showConfirm(DeviceConfirm::Wipe);
}

void MainWindow::showConfirm(int kind)
{
	if (m_confirm) {
		return;
	}
	m_pendingOp = OpNone;
	m_confirm = new DeviceConfirm(static_cast<DeviceConfirm::Kind>(kind), this);
	m_confirm->setEntryCount((m_loggedIn && m_loggedInWidget) ? m_loggedInWidget->entryCount() : -1);
	m_confirm->setLastBackup(lastBackup(), m_deviceState == SignetApplication::STATE_LOGGED_IN &&
				 m_backupRestoreSupported);
	connect(m_confirm, SIGNAL(confirmed()), this, SLOT(confirmAccepted()));
	connect(m_confirm, SIGNAL(closeRequested()), this, SLOT(confirmClosed()));
	connect(m_confirm, SIGNAL(backupFirst()), this, SLOT(confirmBackupFirst()));
	// The rest of the window waits under it.
	if (centralWidget()) {
		centralWidget()->setEnabled(false);
	}
	if (menuBar()) {
		menuBar()->setEnabled(false);
	}
	m_confirm->show();
	m_confirm->raise();
}

void MainWindow::closeConfirm()
{
	if (!m_confirm) {
		return;
	}
	m_confirm->hide();
	m_confirm->deleteLater();
	m_confirm = nullptr;
	if (centralWidget()) {
		centralWidget()->setEnabled(true);
	}
	if (menuBar()) {
		menuBar()->setEnabled(true);
	}
	QStackedWidget *stack = qobject_cast<QStackedWidget *>(centralWidget());
	if (m_loginWindow && stack && stack->currentWidget() == m_loginWindow) {
		m_loginWindow->focusField();
	}
}

void MainWindow::confirmAccepted()
{
	if (!m_confirm) {
		return;
	}
	switch (m_confirm->kind()) {
	case DeviceConfirm::Wipe:
		m_pendingOp = OpWipe;
		break;
	case DeviceConfirm::Reset:
		m_pendingOp = OpReset;
		break;
	case DeviceConfirm::Restore:
		m_pendingOp = OpRestore;
		break;
	}
	if (m_deviceState == SignetApplication::STATE_LOGGED_IN) {
		// The Signet only does these while it's locked, so it locks
		// first. The logout's answer goes on with it.
		m_confirm->showLocking();
		logoutUi();
	} else {
		continuePendingOp();
	}
}

void MainWindow::continuePendingOp()
{
	PendingOp op = m_pendingOp;
	m_pendingOp = OpNone;
	switch (op) {
	case OpWipe:
		beginButtonWait("wipe your Signet", true);
		::signetdev_wipe(nullptr, &m_signetdevCmdToken);
		break;
	case OpRestore:
		if (!m_restoreFile) {
			closeConfirm();
			break;
		}
		beginButtonWait("start restoring your Signet", true);
		::signetdev_begin_device_restore(nullptr, &m_signetdevCmdToken);
		break;
	case OpReset:
		// Next: the new master password, then the press.
		closeConfirm();
		resetDeviceUi();
		break;
	case OpNone:
		break;
	}
}

void MainWindow::confirmClosed()
{
	bool restore = m_confirm && m_confirm->kind() == DeviceConfirm::Restore;
	m_pendingOp = OpNone;
	closeConfirm();
	if (restore && m_restoreFile) {
		m_restoreFile->close();
		delete m_restoreFile;
		m_restoreFile = nullptr;
	}
}

void MainWindow::confirmBackupFirst()
{
	confirmClosed();
	backupNowUi();
}

void MainWindow::backupDevice(QString fileName)
{
	m_backupFile = new QFile(fileName);
	bool result = m_backupFile->open(QFile::ReadWrite | QFile::Truncate);
	if (!result) {
		delete m_backupFile;
		m_backupFile = nullptr;
		SignetApplication::messageBoxError(QMessageBox::Warning, "Back up your Signet",
						   "Couldn\u2019t create the backup file " + QDir::toNativeSeparators(fileName) + ".", this);
		return;
	}
	// Only this user may read it (on Windows, files in the user's own
	// folders are private already).
	m_backupFile->setPermissions(QFile::ReadOwner | QFile::WriteOwner);
	QFileInfo fi(m_backupFile->fileName());
	m_backupWhere = DevicePage::folderText(fi.absolutePath());
	// Sealed backups are kept in memory and sealed in one go at the end,
	// so nothing unsealed reaches the disk.
	m_backupSealing = m_settings.backupSeal.mode != BackupSeal::MODE_OFF;
	BackupSeal::wipe(m_backupPlain);
	if (m_loggedIn && m_loggedInWidget) {
		m_loggedInWidget->showDevicePage();
		m_pendingActivity = DevicePage::Backup;
	}
	beginButtonWait("start backing up your Signet", true);
	m_pendingActivity = -1;
	::signetdev_begin_device_backup(nullptr, &m_signetdevCmdToken);
}

void MainWindow::backupNowUi()
{
	// Always ask where, starting in the folder of the last backup, so
	// each backup goes somewhere chosen on purpose (see the advice on
	// Device and backups). A second backup on the same day gets "-2" and
	// so on.
	if (!m_settings.backupSealDamaged.isEmpty()) {
		QMessageBox ask(QMessageBox::Warning, "Back up your Signet", "Make this backup without sealing?",
				QMessageBox::NoButton, this);
		ask.setInformativeText("Signet Vibe can\u2019t read the Seal backups setting in its config.json, so it "
				       "can\u2019t seal this backup. To fix it, set sealing up again under Device and "
				       "backups, Seal backups.");
		QPushButton *unsealed = ask.addButton("Back up without sealing", QMessageBox::AcceptRole);
		QPushButton *cancel = ask.addButton(QMessageBox::Cancel);
		ask.setDefaultButton(cancel);
		ask.exec();
		if (ask.clickedButton() != unsealed) {
			return;
		}
	}
	QString folder = m_settings.localBackupPath;
	if (!QDir(folder).exists()) {
		folder = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
	}
	// "-sealed" in the name shows which files are sealed.
	QString base = folder + "/" + backupFileBaseName() +
		       (m_settings.backupSeal.mode != BackupSeal::MODE_OFF ? "-sealed" : "");
	QString fileName = base + "." + backupSuffix();
	for (int n = 2; QFile::exists(fileName); n++) {
		fileName = base + "-" + QString::number(n) + "." + backupSuffix();
	}

	QFileDialog *fd = new QFileDialog(this, "Back up your Signet");
	QStringList filters;
	filters.append(backupFilter());
	filters.append("*");
	fd->setDirectory(folder);
	fd->selectFile(fileName);
	fd->setNameFilters(filters);
	fd->setFileMode(QFileDialog::AnyFile);
	fd->setAcceptMode(QFileDialog::AcceptSave);
	fd->setDefaultSuffix(backupSuffix());
	int rc = fd->exec();
	QStringList sl = fd->selectedFiles();
	fd->deleteLater();
	if (!rc || sl.empty()) {
		return;
	}
	m_settings.localBackupPath = QDir::cleanPath(QFileInfo(sl.first()).absolutePath());
	saveSettings();
	backupDevice(sl.first());
}

QDateTime MainWindow::lastLocalBackup()
{
	QDir dir(m_settings.localBackupPath);
	if (!dir.exists()) {
		return QDateTime();
	}
	QFileInfoList files = dir.entryInfoList(QStringList() << backupFilter(), QDir::Files, QDir::Time);
	QString writing = m_backupFile ? QFileInfo(*m_backupFile).absoluteFilePath() : QString();
	qint64 size = (qint64)::signetdev_device_block_size() *
		      (::signetdev_device_num_data_blocks() + ::signetdev_device_num_root_blocks());
	for (const QFileInfo &f : files) {
		// Not the one being written now, nor one cut short.
		if (f.absoluteFilePath() == writing || (size > 0 && f.size() != size)) {
			continue;
		}
		return f.lastModified();
	}
	return QDateTime();
}

QDateTime MainWindow::lastBackup(QString *where)
{
	QDateTime best = m_settings.lastBackup;
	QString place;
	if (best.isValid()) {
		place = DevicePage::folderText(QFileInfo(m_settings.lastBackupFile).absolutePath());
	}
	// Backups made before the app kept track of them.
	QDateTime local = lastLocalBackup();
	if (local.isValid() && (!best.isValid() || local > best.addSecs(60))) {
		best = local;
		place = DevicePage::folderText(m_settings.localBackupPath);
	}
	if (where) {
		*where = place;
	}
	return best;
}

bool MainWindow::passwordSlotsSupported() const
{
	return m_passwordSlots && m_passwordSlots->isVisible();
}

bool MainWindow::passDatabaseFound() const
{
#ifdef Q_OS_UNIX
	return m_passDatabaseFound;
#else
	return false;
#endif
}

void MainWindow::setChallengeRefreshDays(int days)
{
	m_settings.challengeRefreshDays = qBound(0, days, 365);
	saveSettings();
}

void MainWindow::refreshDevicePage()
{
	if (m_loggedInWidget) {
		m_loggedInWidget->devicePage()->refresh();
	}
}

void MainWindow::aboutUi()
{
	bool connected = (m_deviceState == SignetApplication::STATE_LOGGED_IN) || (m_deviceState == SignetApplication::STATE_LOGGED_OUT)
			 || (m_deviceState == SignetApplication::STATE_UNINITIALIZED);
	QDialog *dlg = new About(connected,this);
	dlg->exec();
}

void MainWindow::backupDeviceUi()
{
	backupNowUi();
}

void MainWindow::exportCSVUi()
{
	QMessageBox warning(QMessageBox::Warning, "Export to CSV", "Export your passwords to a file anyone can read?",
		QMessageBox::Ok | QMessageBox::Cancel, this);
	warning.setInformativeText("The file holds all your passwords as plain, unencrypted text. Save it "
				   "somewhere private (not a folder synced to OneDrive, iCloud or similar) and "
				   "delete it as soon as you\u2019re done with it.");
	warning.button(QMessageBox::Ok)->setText("Choose where to save");
	warning.setDefaultButton(QMessageBox::Cancel);
	if (warning.exec() != QMessageBox::Ok) {
		return;
	}
	QFileDialog *fd = new QFileDialog(this, "Export to CSV");
	QStringList filters;
	filters.append("*.zip");
	filters.append("*");
	QString fileName = backupFileBaseName();
	QString documentsPath = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
	QString backupFileName = documentsPath + "/" + fileName + ".zip";
	fd->setNameFilters(filters);

	fd->setDirectory(documentsPath);
	fd->selectFile(fileName);
	fd->setFileMode(QFileDialog::AnyFile);
	fd->setAcceptMode(QFileDialog::AcceptSave);
	fd->setDefaultSuffix(QString("zip"));
	if (!fd->exec()) {
		fd->deleteLater();
		return;
	}
	QStringList sl = fd->selectedFiles();
	fd->deleteLater();
	if (sl.empty())
		return;
	{
		// Create the file first so only this user can read it.
		QFile exportFile(sl.first());
		if (exportFile.open(QFile::WriteOnly | QFile::Truncate)) {
			exportFile.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
			exportFile.close();
		}
	}
	m_backupZipFile = zipOpen(QFile::encodeName(sl.first()).constData(), APPEND_STATUS_CREATE);
	if (!m_backupZipFile) {
		SignetApplication::messageBox(QMessageBox::Warning, "Export to CSV", "Couldn\u2019t make the file",
			"Signet Vibe couldn\u2019t create the CSV archive there. Choose another folder, then try again.", this);
		return;
	}
	m_exportFileName = sl.first();
	if (m_loggedIn && m_loggedInWidget) {
		m_loggedInWidget->showDevicePage();
		m_pendingActivity = DevicePage::Export;
	}
	beginButtonWait("export your entries to a CSV file", true);
	m_pendingActivity = -1;
	m_startedExport = true;
	::signetdev_read_all_uids(nullptr, &m_signetdevCmdToken, 0);
}

void MainWindow::importDone(bool success)
{
	m_dbImportController->deleteLater();
	m_dbImportController = nullptr;
}

void MainWindow::startImport(DatabaseImporter *importer)
{
	SignetApplication *app = SignetApplication::get();
	int majorVer;
	int minorVer;
	int stepVer;
	app->getConnectedFirmwareVersion(majorVer, minorVer, stepVer);
	bool useUpdateUids =
		(
			(m_deviceType == SIGNETDEV_DEVICE_ORIGINAL) &&
			(majorVer == 1) &&
			(
			(minorVer > 3) ||
				(
					(minorVer == 3) &&
					(stepVer >= 3)
				)
			)
		) ||
		(
			m_deviceType == SIGNETDEV_DEVICE_HC
		);
	m_dbImportController = new DatabaseImportController(importer, m_loggedInWidget, useUpdateUids);
	connect(m_dbImportController, SIGNAL(done(bool)), this, SLOT(importDone(bool)));
	m_dbImportController->start();
}

void MainWindow::importKeePassUI()
{
	DatabaseImporter *importer = new KeePassImporter(this);
	startImport(importer);
}

#include "cleartextpasswordselector.h"

void MainWindow::passwordSlotsUi()
{
	::signetdev_read_cleartext_password_names(nullptr, &m_signetdevCmdToken);
}

void MainWindow::signetdevReadCleartextPasswordNames(signetdevCmdRespInfo info, QVector<int> formats, QStringList names)
{
	if (info.resp_code == OKAY) {
		cleartextPasswordSelector *s = new cleartextPasswordSelector(formats, names, this);
		s->setAttribute(Qt::WA_DeleteOnClose);
		s->show();
	}
}

#ifdef Q_OS_UNIX
void MainWindow::importPassUI()
{
	DatabaseImporter *importer = new PassImporter(this);
	startImport(importer);
}
#endif

void MainWindow::importCSVUI()
{
	QList<esdbTypeModule *> typeModules = m_loggedInWidget->getTypeModules();

	DatabaseImporter *importer = new CSVImporter(typeModules, this);
	startImport(importer);
}

QByteArray MainWindow::readBackupFile(const QString &fileName, QString *sealNote)
{
	QFile file(fileName);
	// Far bigger than any Signet backup; keeps a wrong pick from filling memory.
	const qint64 maxSize = 64 * 1024 * 1024;
	if (!file.open(QFile::ReadOnly) || file.size() > maxSize) {
		SignetApplication::messageBox(QMessageBox::Warning, "Restore from a backup", "Couldn\u2019t open the backup file",
			file.isOpen() ? QString("The file is far too big for a Signet backup. Choose another file.") :
			QString("Check that the file is still there and that you can read it."), this);
		return QByteArray();
	}
	QByteArray data = file.readAll();
	file.close();
	if (!BackupSeal::isSealed(data)) {
		if (m_settings.backupSeal.mode != BackupSeal::MODE_OFF) {
			*sealNote = "It isn\u2019t sealed.";
		}
		return data;
	}
	BackupSeal::Header header;
	if (!BackupSeal::readHeader(data, &header)) {
		SignetApplication::messageBox(QMessageBox::Warning, "Restore from a backup", "Couldn\u2019t open the backup file",
			"It\u2019s a sealed backup, but it\u2019s damaged or was sealed by a newer version of Signet Vibe. "
			"Nothing was restored.", this);
		return QByteArray();
	}
	// Opened in memory: nothing is written to the Signet, or to the
	// disk, unless the whole file checks out.
	OpenSealedBackupDialog d(data, this);
	if (d.exec() != QDialog::Accepted) {
		return QByteArray();
	}
	*sealNote = "It was " + OpenSealedBackupDialog::sealedWith(header) + " and opened fine.";
	return d.takePlain();
}

void MainWindow::sealBackupsUi()
{
	SealBackupsDialog *d = new SealBackupsDialog(this);
	connect(d, SIGNAL(changed()), this, SLOT(refreshDevicePage()));
	connect(d, SIGNAL(finished(int)), d, SLOT(deleteLater()));
	d->show();
}

void MainWindow::restoreDeviceUi()
{
	QFileDialog *fd = new QFileDialog(this, "Choose a backup to restore");
	QStringList filters;
	filters.append(backupFilter());
	filters.append("*");
	fd->setDirectory(m_settings.localBackupPath);
	fd->setNameFilters(filters);
	fd->setFileMode(QFileDialog::AnyFile);
	fd->setAcceptMode(QFileDialog::AcceptOpen);
	fd->setDefaultSuffix(backupSuffix());
	if (!fd->exec()) {
		fd->deleteLater();
		return;
	}
	QStringList sl = fd->selectedFiles();
	fd->deleteLater();
	if (sl.empty()) {
		return;
	}
	QString sealNote;
	QByteArray data = readBackupFile(sl.first(), &sealNote);
	if (data.isEmpty()) {
		return;
	}
	if (data.size() != ::signetdev_device_block_size() * (::signetdev_device_num_data_blocks() + ::signetdev_device_num_root_blocks())) {
		BackupSeal::wipe(data);
		SignetApplication::messageBox(QMessageBox::Warning, "Restore from a backup", "This isn\u2019t a backup of this Signet",
			"The file is the wrong size for a Signet backup, so nothing was restored. Choose another file.", this);
		return;
	}
	if (m_restoreFile) {
		delete m_restoreFile;
	}
	QBuffer *buffer = new QBuffer();
	buffer->setData(data);
	BackupSeal::wipe(data);
	buffer->open(QIODevice::ReadOnly);
	m_restoreFile = buffer;

	if (m_deviceState == SignetApplication::STATE_UNINITIALIZED) {
		// Nothing on it to lose.
		beginButtonWait("start restoring your Signet", true);
		::signetdev_begin_device_restore(nullptr, &m_signetdevCmdToken);
		return;
	}
	// It replaces what's on the Signet now, so ask first.
	QFileInfo fi(sl.first());
	showConfirm(DeviceConfirm::Restore);
	if (m_confirm) {
		m_confirm->setRestoreFile(fi.fileName(), fi.lastModified(), sealNote);
	}
}

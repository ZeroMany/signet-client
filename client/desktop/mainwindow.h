#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QComboBox>
#include <QList>
#include <QListView>
#include <QLineEdit>
#include <QMessageBox>
#include <QMainWindow>
#include <QApplication>

#include "esdbmodel.h"
#include "systemtray.h"
#include "signetapplication.h"
#include "localsettings.h"
#include "esdbgenericmodule.h"

#include <QVector>

#include "zip.h"

struct signetdevCmdRespInfo;

namespace Ui
{
class MainWindow;
}

#include <map>
#include <QCloseEvent>
#include <QAction>
#include <QTimer>
#include <QDateTime>
#include <QString>
#include <QPointer>

class ButtonWaitDialog;
class ChallengeRefresh;
class ButtonWaitWidget;
class QFile;
class LoginWindow;
class SettingsWindow;
class ThemeButton;
class QProgressBar;
class QMenu;
class QStackedWidget;
class QByteArray;
struct esdbTypeModule;
class KeyboardLayoutTester;
class Database;
class keePassImportController;
class DatabaseImportController;
class DatabaseImporter;
class LoggedInWidget;
class QFileDialog;
class UnlockStatusPage;
class DeviceConfirm;
struct exportType {
	QList<QVector<QString> > m_data;
	QMap<QString, int> m_exportFieldMap;
	QVector<QString> m_exportField;
};

class MainWindow : public QMainWindow
{
	Q_OBJECT
	QString m_backupDirectory;
	localSettings m_settings;
	esdbTypeModule *m_genericTypeModule;
	esdbTypeModule *m_accountTypeModule;
	esdbTypeModule *m_bookmarkTypeModule;
	esdbTypeModule *m_genericModule;
	QPointer<LoggedInWidget> m_loggedInWidget;

public:
	// Writes the settings to config.json (see appdirs.h for where).
	void saveSettings();
	// Before a login key is made from the connected Signet's settings:
	// if they are weaker than this computer has seen (see unlockmemory.h),
	// warns and returns true only if the person chooses to go on.
	bool confirmUnlockSettings(const QString &title, QWidget *parent);
	// Notes the connected Signet's settings after it unlocked.
	void rememberUnlockedSignet();
	explicit MainWindow(QWidget *parent = 0);
	void closeEvent(QCloseEvent *event);
	bool eventFilter(QObject *watched, QEvent *event);
	~MainWindow();

	static QString csvQuote(const QString &s);

	localSettings *getSettings()
	{
		return &m_settings;
	}

	QStackedWidget *loggedInStack()
	{
		return m_loggedInStack;
	}

	enum signetdev_device_type deviceType() const
	{
		return m_deviceType;
	}

	// True if the YubiKey challenge should be refreshed after this unlock.
	bool challengeRefreshDue() const;
	// Called by the unlock window after a successful YubiKey unlock when a
	// refresh is due. Kept in memory only until the refresh is offered.
	void setPendingChallengeRefresh(const QString &password, const QByteArray &loginKey);
	// The steps of the unlock that just worked (Password, YubiKey, ...),
	// shown while the vault opens.
	void setUnlockSteps(const QStringList &steps)
	{
		m_unlockSteps = steps;
	}

	// The newest backup the app knows of (invalid if none), and where it
	// went: "Documents > SignetBackups on this computer".
	QDateTime lastBackup(QString *where = nullptr);
	// The newest backup file in the backup folder on this computer.
	QDateTime lastLocalBackup();
	bool backupRestoreSupported() const
	{
		return m_backupRestoreSupported;
	}
	// The original Signet's password slots (firmware 1.3.2 and later).
	bool passwordSlotsSupported() const;
	// A pass folder (password-store) was found to import.
	bool passDatabaseFound() const;
	// Starts the auto-lock time again, from the setting (Settings calls
	// it when the setting changes).
	void restartAutoLockTimer();
private:
	QString m_refreshPassword;
	QByteArray m_refreshLoginKey;
	QPointer<ChallengeRefresh> m_challengeRefresh;
	void clearPendingChallengeRefresh();
	Database *m_keePassDatabase;
	QProgressBar *m_wipeProgress;
	QWidget *m_wipingWidget;
	bool m_connected;
	bool m_quitting;
	// "Couldn't save the settings" was shown (it's shown once).
	bool m_saveWarned;
	// The connected Signet's id in the unlock note, and the one whose
	// weaker settings the person chose to accept while the app runs.
	QString m_connectedSignetId;
	QString m_weakerConfirmedId;
	QMenu *m_fileMenu;
	QMenu *m_deviceMenu;
	QStackedWidget *m_loggedInStack;
	QPointer<UnlockStatusPage> m_connectingPage;
	// Both go away by themselves if the page holding them is replaced.
	QPointer<ButtonWaitWidget> m_buttonWaitWidget;
	// The unlock card, while the Signet is locked. Its button press is
	// shown in the card.
	QPointer<LoginWindow> m_loginWindow;
	QPointer<SettingsWindow> m_settingsWindow;
	QPointer<ThemeButton> m_cornerDevice;
	QPointer<ThemeButton> m_cornerSettings;
	// Where the button prompt is shown.
	enum WaitHost {
		WaitNone,
		WaitLoggedIn,   // under the list of entries
		WaitDevicePage, // in Device and backups (backups and exports)
		WaitLogin,      // in the unlock card
		WaitConfirm,    // in the wipe (or reset, or restore) confirmation
		WaitPage        // a page of its own
	} m_waitHost;
	// Set while starting a backup or an export from the unlocked app, so
	// its button prompt goes to Device and backups.
	int m_pendingActivity;
	// "Wipe this Signet?" and the like, over the window.
	QPointer<DeviceConfirm> m_confirm;
	// What to do once the Signet has locked itself for it.
	enum PendingOp {
		OpNone,
		OpWipe,
		OpReset,
		OpRestore
	} m_pendingOp;
	void showConfirm(int kind);
	void closeConfirm();
	// The Signet was just wiped: the set-up page says it's empty.
	bool m_justWiped;
	QStringList m_unlockSteps;
	// "Your vault is open", shown a moment before the accounts.
	QPointer<UnlockStatusPage> m_loadingPage;
	QTimer m_openAccountsTimer;
	QStringList unlockStepsForDevice() const;
	bool m_loggedIn;
	QTimer m_connectingTimer;
	// Logs out after a while without keyboard or mouse use in the app
	QTimer m_autoLockTimer;
	// Locks the Signet when the computer locks or sleeps.
	class SystemLockWatcher *m_systemLockWatcher;
	QTimer m_systemLockRetry;
	int m_systemLockTries;
	bool m_wasConnected;

	keePassImportController *m_keePassImportController;

	QMap<QString, exportType> m_exportData;

	enum SignetApplication::device_state m_deviceState;

	QPointer<QWidget> m_buttonWaitPage;
	QProgressBar *m_backupProgress;
	DatabaseImportController *m_dbImportController;
	int m_backupBlock;
	QFile *m_backupFile;
	// Sealed backups: the blocks wait here and are sealed at the end.
	bool m_backupSealing;
	QByteArray m_backupPlain;
	// Where the backup goes, for "Saving to Documents > SignetBackups".
	QString m_backupWhere;
	zipFile m_backupZipFile;
	QString m_exportFileName;
	enum SignetApplication::device_state m_backupPrevState;

	QWidget *m_restoreWidget;
	QProgressBar *m_restoreProgress;
	int m_restoreBlock;
	// The backup being restored, read whole (and opened, if sealed).
	QIODevice *m_restoreFile;

	QTimer m_resetTimer;

	QWidget *m_uninitPrompt;
	QMenu *m_exportMenu;
	QMenu *m_importMenu;

	QAction *m_saveAction;
	QAction *m_settingsAction;
	QAction *m_exportCSVAction;
	QAction *m_importKeePassAction;
	QAction *m_importCSVAction;
	QAction *m_backupAction;
	QAction *m_restoreAction;
	QAction *m_passwordSlots;
	QAction *m_logoutAction;
	QAction *m_wipeDeviceAction;
	QAction *m_eraseDeviceAction;
	QAction *m_changePasswordAction;
	QAction *m_hardwareKeyAction;
	enum signetdev_device_type m_deviceType;
	int m_signetdevCmdToken;
	bool m_startedExport;
	bool m_backupRestoreSupported;
	KeyboardLayoutTester *m_keyboardLayoutTester;

	QLabel *m_uninitTestButtonCountWidget;
	int m_uninitTestButtonCount;


#ifdef Q_OS_UNIX
	QAction *m_importPassAction;
	bool m_passDatabaseFound;
#endif

	void loadSettings();
	void showEvent(QShowEvent *event);
	void backupDevice(QString fileName);
	QString backupFileBaseName();
#ifdef _WIN32
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
	bool nativeEvent(const QByteArray &eventType, void *message, qintptr *result) override;
#else
	bool nativeEvent(const QByteArray &eventType, void *message, long *result) override;
#endif
#endif
	void startImport(DatabaseImporter *importer);
public:
	bool connected() const
	{
		return m_connected;
	}
	void endButtonWait();
	ButtonWaitWidget *beginButtonWait(QString action, bool longPress);
private:
	void writeSealedBackup();
	// Restoring: reads a backup file, opening it first if it's sealed.
	// The data, or empty if it couldn't be read or opened (already said).
	QByteArray readBackupFile(const QString &fileName, QString *sealNote);
private slots:
	void keySettingsChanged();
	void autoLockTimeout();
	void systemLocking(int reason);
	void lockForSystem();
	void settingDialogFinished(int rc);
	void restoreError();
	void backupError();
	void importDone(bool success);
	void keyboardLayoutNotConfiguredDialogFinished(int rc);
public slots:
	void signetDevEvent(int);
	void deviceOpened(enum signetdev_device_type dev_type);
	void deviceClosed();
	void signetdevCmdResp(signetdevCmdRespInfo info);
	void signetdevGetProgressResp(signetdevCmdRespInfo info, signetdev_get_progress_resp_data data);
	void signetdevStartupResp(signetdevCmdRespInfo info, signetdev_startup_resp_data resp);
	void signetdevReadBlockResp(signetdevCmdRespInfo info, QByteArray block);
	void signetdevReadAllUIdsResp(signetdevCmdRespInfo info, int id, QByteArray data, QByteArray mask);
	void signetdevReadCleartextPasswordNames(signetdevCmdRespInfo info, QVector<int> formats, QStringList names);

	void connectionError();
	void messageReceived(QString);
	void open();
	void buttonWaitTimeout();
	void buttonWaitCancel();
private:
	void setCentralStack(QWidget *w);
	// A page that lays itself out (the unlock pages), filling the window.
	void setCentralPage(QWidget *w);
	QWidget *makeLockedCorner();
	QList<QAction *> lockedDeviceActions() const;
	void updateLockedCorner();
	void showLockedDeviceMenu();
	// Puts a page of the older look in a centered column, so it doesn't
	// sit in the corner of the bigger window.
	static QWidget *centered(QWidget *w, int maxWidth = 560);
	void updateMenuBar();
	void applyWindowSizeRules();
	QString backupFilter();
	QString backupSuffix();
	bool uninitializedWipeSupported();
public slots:
	void abort();
	void quit();
	// The Signet has a new salt (refresh, new YubiKey, new password).
	void noteChallengeRefreshed();
	void startChallengeRefresh();
	void challengeRefreshFinished();
	void enterDeviceState(int);
	void logoutUi();
	void changePasswordUi();
	void hardwareKeyUi();
	// Seal backups (see backupseal.h) for Device and backups.
	void sealBackupsUi();
	// Reset (or set up, if the Signet is empty): asks first, then the
	// new master password.
	void eraseDeviceUi();
	// The new master password, then the press.
	void resetDeviceUi();
	// Back up now, to the backup folder.
	void backupNowUi();
	// Back up to a file of your choice.
	void backupDeviceUi();
	void restoreDeviceUi();
	void wipeDeviceUi();
	void setChallengeRefreshDays(int days);
	void refreshDevicePage();
	void confirmAccepted();
	void confirmClosed();
	void confirmBackupFirst();
	void continuePendingOp();
	void resetTimer();
	void connectingTimer();
	void openAccountsNow();
	void background();
	void openSettingsUi();
	void importKeePassUI();
	void passwordSlotsUi();
#ifdef Q_OS_UNIX
	void importPassUI();
#endif
	void importCSVUI();
	void exportCSVUi();
	void aboutUi();
	void applyKeyboardLayoutChanges();
	void keyboardLayoutTesterClosing(bool applyChanges);
};

#endif // MAINWINDOW_H

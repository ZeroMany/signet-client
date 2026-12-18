#ifndef SIGNETAPPLICATION_H
#define SIGNETAPPLICATION_H

#include <QObject>
#include <QMessageBox>
#include <qdatetime.h>
#include <qmetatype.h>
#ifndef Q_OS_ANDROID
#include <QtSingleApplication>
class SystemTray;
class MainWindow;
#else
#include <QApplication>
#include <QQmlApplicationEngine>
class SignetDeviceManager;
#endif
#include <QVector>

class QMessageBox;
class QByteArray;
class QString;


struct signetdevCmdRespInfo {
	void *param;
	int token;
	int cmd;
	int resp_code;
	int end_device_state;
	int messages_remaining;
};

extern "C" {
#include "signetdev/host/signetdev.h"
#include "signetdev/common/signetdev_hc_common.h"
}

#ifndef Q_OS_ANDROID
#include "systemtray.h"
#endif

Q_DECLARE_METATYPE(signetdevCmdRespInfo)
Q_DECLARE_METATYPE(signetdev_startup_resp_data)
Q_DECLARE_METATYPE(signetdev_get_progress_resp_data)
Q_DECLARE_METATYPE(cleartext_pass)
Q_DECLARE_METATYPE(enum signetdev_device_type)

class SignetAsyncListener
{
public:
	virtual void signetdevEventAsync(int eventType) = 0;
};

#ifdef Q_OS_ANDROID
class SignetApplication : public QApplication
#else
class SignetApplication : public QtSingleApplication
#endif
{
	Q_OBJECT
	static SignetApplication *g_singleton;
public:
	SignetApplication(int &argc, char **argv);
	~SignetApplication();
	void init(bool startInTray);
	static QMessageBox *messageBoxError(QMessageBox::Icon icon, const QString &title, const QString &text, QWidget *parent);
	static QMessageBox *messageBoxWarn(const QString &title, const QString &text, QWidget *parent);
	// A note in the new look: a short headline ("Couldn't open the
	// file") and, under it, what happened and what to do.
	static QMessageBox *messageBox(QMessageBox::Icon icon, const QString &title, const QString &headline,
				       const QString &detail, QWidget *parent);
	static SignetApplication *get()
	{
		return g_singleton;
	}
#ifndef Q_OS_ANDROID
	MainWindow *mainWindow() const
	{
		return m_main_window;
	}
#endif
private:
	int m_iconPixelsDefault;
	int m_textPixelsDefault;
	int m_largeTextPixelsDefault;
#ifndef Q_OS_ANDROID
	SystemTray *m_systray;
	MainWindow *m_main_window;

#else
	QQmlApplicationEngine m_qmlEngine;
	SignetDeviceManager *m_signetDeviceManager;
#endif
	static void deviceOpenedS(enum signetdev_device_type dev_type, void *this_);
	static void deviceClosedS(void *this_);
	static void commandRespS(void *cb_param, void *cmd_user_param, int cmd_token, int cmd, int end_device_state, int messages_remaining, int resp_code, const void *resp_data);
	static void deviceEventS(void *cb_param, int event_type, const void *data, int data_len);
	static void connectionErrorS(void *cb_param);
	static void generateScryptKey(const QString &password, QByteArray &key, const QByteArray &salt, unsigned int N, unsigned int r, unsigned int s);
	QByteArray m_hashfn;
	QByteArray m_salt;
	int m_keyLength;
	int m_saltLength;
	int m_DBFormat;
	int m_fwVersionMaj;
	int m_fwVersionMin;
	int m_fwVersionStep;
	enum signetdev_device_type m_deviceType;
	enum hc_boot_mode m_bootMode;
	SignetAsyncListener *m_signetAsyncListener;
public:
	int defaultIconHeight() {
		return m_iconPixelsDefault;
	}
	int defaultTextHeight() {
		return m_textPixelsDefault;
	}
	int largeTextHeight() {
		return m_largeTextPixelsDefault;
	}
#ifdef Q_OS_ANDROID
	QQmlApplicationEngine &qmlEngine()
	{
		return m_qmlEngine;
	}
#else
#endif
	enum device_state {
		STATE_INVALID,
		STATE_NEVER_SHOWN,
		STATE_DISCONNECTING,
		STATE_DISCONNECTED,
		STATE_CONNECTING,
		STATE_STARTING_DEVICE,
		STATE_RESET,
		STATE_UNINITIALIZED,
		STATE_LOGGED_OUT,
		STATE_LOGGED_IN_LOADING_ACCOUNTS,
		STATE_LOGGED_IN,
		STATE_WIPING,
		STATE_RESTORING,
		STATE_BACKING_UP,
		STATE_EXPORTING,
		STATE_BOOTLOADER
	};

	// The version and release date are set in version.pri.
	static QDate getReleaseDate()
	{
		return QDate(SIGNET_RELEASE_DATE / 10000,
			     SIGNET_RELEASE_DATE / 100 % 100,
			     SIGNET_RELEASE_DATE % 100);
	}

	// The plain version numbers (see version.pri): 0.9.18.1 for
	// 1.0 Alpha 1, 0.9.19.1 for 1.0 Beta 1, then 1.0.0.0.
	void getClientVersion(int &major, int &minor, int &step, int &subStep)
	{
		major = SIGNET_NUMBER_MAJOR;
		minor = SIGNET_NUMBER_MINOR;
		step = SIGNET_NUMBER_STEP;
		subStep = SIGNET_NUMBER_SUBSTEP;
	}

	// The version as people see it: "1.0 Alpha 1" in the alpha,
	// "1.0 Beta 1" in the beta, else "1.0.0". The Android app shows the
	// same text.
	static QString versionText()
	{
		QString text = QString::number(SIGNET_VERSION_MAJOR) + "." +
			       QString::number(SIGNET_VERSION_MINOR);
		if (SIGNET_VERSION_ALPHA > 0) {
			return text + " Alpha " + QString::number(SIGNET_VERSION_ALPHA);
		}
		if (SIGNET_VERSION_BETA > 0) {
			return text + " Beta " + QString::number(SIGNET_VERSION_BETA);
		}
		return text + "." + QString::number(SIGNET_VERSION_PATCH);
	}

	// The same version in plain numbers, as the Windows file details and
	// the Mac Info.plist show it: 0.9.19.1 for 1.0 Beta 1.
	static QString versionNumbers()
	{
		QString numbers = QString::number(SIGNET_NUMBER_MAJOR) + "." +
				  QString::number(SIGNET_NUMBER_MINOR) + "." +
				  QString::number(SIGNET_NUMBER_STEP);
		if (SIGNET_NUMBER_SUBSTEP != 0) {
			numbers += "." + QString::number(SIGNET_NUMBER_SUBSTEP);
		}
		return numbers;
	}

	void getFirmwareVersion(int &major, int &minor, int &step);

	void getConnectedFirmwareVersion(int &major, int &minor, int &step)
	{
		major = m_fwVersionMaj;
		minor = m_fwVersionMin;
		step = m_fwVersionStep;
	}

	void setConnectedFirmwareVersion(int major, int minor, int step)
	{
		m_fwVersionMaj = major;
		m_fwVersionMin = minor;
		m_fwVersionStep = step;
	}

	QByteArray getHashfn()
	{
		return m_hashfn;
	}

	QByteArray getSalt()
	{
		return m_salt;
	}

	int getKeyLength()
	{
		return m_keyLength;
	}

	int getSaltLength()
	{
		return m_keyLength;
	}

	int getDBFormat()
	{
		return m_DBFormat;
	}

	void setHashfn(QByteArray hashfn)
	{
		m_hashfn = hashfn;
	}

	void setSalt(QByteArray salt)
	{
		m_salt = salt;
	}

	// For new settings this app has just written to the Signet (a new
	// password, YubiKey setting or challenge), not for what the Signet
	// reports when it connects.
	void setKeySettings(const QByteArray &hashfn, const QByteArray &salt)
	{
		m_hashfn = hashfn;
		m_salt = salt;
		emit keySettingsChanged();
	}

	void setKeyLength(int keyLength)
	{
		m_keyLength = keyLength;
	}

	void setSaltLength(int saltLength)
	{
		m_saltLength = saltLength;
	}

	void setBootMode(enum hc_boot_mode mode)
	{
		m_bootMode = mode;
	}

	void setDeviceType(enum signetdev_device_type dev_type)
	{
		m_deviceType = dev_type;
	}

	enum hc_boot_mode getBootMode()
	{
		return m_bootMode;
	}

	void setDBFormat(int DBFormat)
	{
		m_DBFormat = DBFormat;
	}

	// Leaves key empty if the settings are unsafe or scrypt fails.
	static void generateKey(const QString &password, QByteArray &key, const QByteArray &hashfn, const QByteArray &salt, int keyLength);
	void setAsyncListener(SignetAsyncListener *l);
signals:
	void deviceOpened(enum signetdev_device_type dev_type);
	void deviceClosed();
	void connectionError();
	void signetdevCmdResp(const signetdevCmdRespInfo info);
	void signetdevGetProgressResp(signetdevCmdRespInfo info, signetdev_get_progress_resp_data resp);
	void signetdevStartupResp(signetdevCmdRespInfo info, signetdev_startup_resp_data resp);
	void signetdevReadUIdResp(signetdevCmdRespInfo info, QByteArray data, QByteArray mask);
	void signetdevReadAllUIdsResp(signetdevCmdRespInfo info, int id, QByteArray data, QByteArray mask);
	void signetdevReadBlockResp(signetdevCmdRespInfo info, QByteArray block);
	void signetdevGetRandBits(signetdevCmdRespInfo info, QByteArray block);
	void signetdevReadCleartextPasswordNames(signetdevCmdRespInfo info, QVector<int> f, QStringList l);
	void signetdevReadCleartextPassword(signetdevCmdRespInfo info, cleartext_pass pass);
	void signetdevEvent(int event_type);
	void signetdevTimerEvent(int seconds_remaining);
	// See setKeySettings().
	void keySettingsChanged();
public slots:
#ifndef Q_OS_ANDROID
	void trayActivated(QSystemTrayIcon::ActivationReason reason);
#endif
private slots:
#if defined(Q_OS_UNIX) && !defined(Q_OS_ANDROID)
	void quitSignalReceived(int sig);
#endif
};

#endif // SIGNETAPPLICATION_H

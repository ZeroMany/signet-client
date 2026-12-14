#ifndef SIGNETDEVICEMANAGER_H
#define SIGNETDEVICEMANAGER_H

// The phone app's logic: connect to the Signet, unlock it (password, and
// the YubiKey if the Signet needs one), list the accounts, and copy a
// username or password. The phone app never changes the vault.

#include "signetapplication.h"
#include "esdb.h"

#include <QObject>
#include <QTimer>
#include <QElapsedTimer>
#include <QQmlApplicationEngine>
#include <QSet>
#include <QStringList>

#include "esdb/account/esdbaccountmodule.h"
#include "esdb/esdb.h"

class EsdbEntryModel;
class EsdbGroupModel;

namespace HwKey {
class LoginKeyBuilder;
}

class SignetDeviceManager : public QObject, public SignetAsyncListener
{
	Q_OBJECT
	enum SignetApplication::device_state m_deviceState;
	int m_signetdevCmdToken;
	QTimer m_connectingTimer;
	QQmlApplicationEngine &m_qmlEngine;
	HwKey::LoginKeyBuilder *m_keyBuilder;
	bool m_hwKeyRequired;
	// The phone was locked while the Signet was waiting for its button
	// press to unlock: log out again as soon as it unlocks.
	bool m_lockWhenUnlocked;
	int m_hwKeySlot;
	void setLoaderSource(QString str);
	QObject *findQMLObject(QString name);
	QObject *loginComponent();
	void callQml(QObject *obj, const char *function, const QVariant &a = QVariant(), const QVariant &b = QVariant());
	void updateHardwareKeyInfo();
	QList<esdbEntry *> m_entries;
	QList<esdbEntry *> m_entriesFiltered;
	esdbAccountModule m_acctTypeModule;
	EsdbEntryModel *m_model;
	EsdbGroupModel *m_groupModel;
	QSet<QString> m_groups;
	QStringList m_groupsSorted;
	QObject *m_loadingProgress;
	QString m_filterGroup;
	QString m_filterEntry;
	int m_entriesLoaded;
	int m_entriesUnreadable;
	// Lock after this long without the app being used.
	QTimer m_idleTimer;
	QElapsedTimer m_sinceLastUse;
	void filterEntries(QString groupName, QString search);
	void clearEntries();
	bool eventFilter(QObject *obj, QEvent *event) override;
public:
	explicit SignetDeviceManager(QQmlApplicationEngine &engine, QObject *parent = nullptr);
	~SignetDeviceManager() override;

	void signetdevEventAsync(int eventType) override;

	// Called on Android's main thread when the phone's screen turns off.
	// Logs the Signet out straight away (Qt may already be paused by
	// then), and has the app show the unlock screen when it resumes.
	static void phoneScreenLocked();
signals:
	void abort();
public slots:
	void connectingTimer();
	void connectionError();
	void enterDeviceState(int);
	void deviceOpened();
	void deviceClosed();
	void signetdevCmdResp(signetdevCmdRespInfo info);
	void signetdevEvent(int eventType);
	void signetdevStartupResp(signetdevCmdRespInfo info, signetdev_startup_resp_data resp);
	void signetdevReadUIdResp(signetdevCmdRespInfo info, QByteArray data, QByteArray mask);
	void signetdevReadAllUIdsResp(signetdevCmdRespInfo info, int id, QByteArray data, QByteArray mask);
private slots:
	void loaded();
	void loginSignal(QString password, bool useRecovery, QString recoverySecret);
	void cancelTouchSignal();
	void keyBuilderTouchNeeded(int slot);
	void keyBuilderTouchAgain(int slot);
	void keyBuilderFinished(int status);
	void lockSignal();
	void idleTimeout();
	void screenLocked();
	void applicationStateChanged(Qt::ApplicationState state);
	void filterTextChangedSignal(QString text);
	void filterGroupChangedSignal(int index);
	void copyUsernameSignal(int index);
	void copyPasswordSignal(int index);
};

#endif // SIGNETDEVICEMANAGER_H

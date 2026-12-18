#include "systemlockwatcher.h"

#include <QWidget>

SystemLockWatcher::SystemLockWatcher(QWidget *window, QObject *parent) :
	QObject(parent),
	m_platform(nullptr)
{
	start(window);
}

SystemLockWatcher::~SystemLockWatcher()
{
	stop();
}

void SystemLockWatcher::notify(Reason reason)
{
	emit systemLocking((int)reason);
}

void SystemLockWatcher::prepareForSleep(bool start)
{
	// logind sends true just before sleeping and false after waking.
	if (start) {
		notify(Sleeping);
	}
}

void SystemLockWatcher::sessionLock()
{
	notify(ScreenLocked);
}

void SystemLockWatcher::screenSaverActiveChanged(bool active)
{
	// The screen saver starts when the screen locks. (On most desktops
	// it is the lock screen.)
	if (active) {
		notify(ScreenLocked);
	}
}

#if defined(Q_OS_WIN)

#include <QAbstractNativeEventFilter>
#include <QCoreApplication>
#include <windows.h>
#include <wtsapi32.h>

namespace {

class SessionEventFilter : public QAbstractNativeEventFilter
{
public:
	SystemLockWatcher *watcher = nullptr;
	HWND window = nullptr;

	bool nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result) override
	{
		Q_UNUSED(result);
		if (eventType != "windows_generic_MSG" || !message) {
			return false;
		}
		const MSG *msg = static_cast<const MSG *>(message);
		if (msg->message == WM_WTSSESSION_CHANGE) {
			switch (msg->wParam) {
			case WTS_SESSION_LOCK:      // Windows+L, or locked by a policy
			case WTS_CONSOLE_DISCONNECT: // another user switched in
			case WTS_REMOTE_DISCONNECT:
				watcher->notify(SystemLockWatcher::ScreenLocked);
				break;
			default:
				break;
			}
		} else if (msg->message == WM_POWERBROADCAST && msg->wParam == PBT_APMSUSPEND) {
			watcher->notify(SystemLockWatcher::Sleeping);
		}
		// Let Qt see the messages too.
		return false;
	}
};

} // namespace

void SystemLockWatcher::start(QWidget *window)
{
	SessionEventFilter *filter = new SessionEventFilter();
	filter->watcher = this;
	if (window) {
		// Creates the native window if it doesn't exist yet. It also
		// gets the messages while hidden in the tray.
		filter->window = (HWND)window->winId();
		WTSRegisterSessionNotification(filter->window, NOTIFY_FOR_THIS_SESSION);
	}
	QCoreApplication::instance()->installNativeEventFilter(filter);
	m_platform = filter;
}

void SystemLockWatcher::stop()
{
	SessionEventFilter *filter = static_cast<SessionEventFilter *>(m_platform);
	if (!filter) {
		return;
	}
	if (QCoreApplication::instance()) {
		QCoreApplication::instance()->removeNativeEventFilter(filter);
	}
	if (filter->window) {
		WTSUnRegisterSessionNotification(filter->window);
	}
	delete filter;
	m_platform = nullptr;
}

#elif defined(Q_OS_MACOS)

// See systemlockwatcher_mac.mm.

#elif defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)

#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusObjectPath>
#include <QDBusReply>
#include <unistd.h>

void SystemLockWatcher::start(QWidget *window)
{
	Q_UNUSED(window);
	QDBusConnection system = QDBusConnection::systemBus();
	if (system.isConnected()) {
		system.connect("org.freedesktop.login1", "/org/freedesktop/login1",
			       "org.freedesktop.login1.Manager", "PrepareForSleep",
			       this, SLOT(prepareForSleep(bool)));
		// This app's own login session: "loginctl lock-session" and most
		// desktops' lock screens send it Lock.
		QDBusInterface manager("org.freedesktop.login1", "/org/freedesktop/login1",
				       "org.freedesktop.login1.Manager", system);
		QString session;
		QDBusReply<QDBusObjectPath> byPid = manager.call("GetSessionByPID", (quint32)getpid());
		if (byPid.isValid()) {
			session = byPid.value().path();
		} else {
			QDBusReply<QDBusObjectPath> automatic = manager.call("GetSession", QString("auto"));
			if (automatic.isValid()) {
				session = automatic.value().path();
			}
		}
		if (!session.isEmpty()) {
			system.connect("org.freedesktop.login1", session, "org.freedesktop.login1.Session",
				       "Lock", this, SLOT(sessionLock()));
		}
	}
	QDBusConnection desktop = QDBusConnection::sessionBus();
	if (desktop.isConnected()) {
		// The screen savers of the common desktops, from any sender.
		const char *const savers[][2] = {
			{"/org/freedesktop/ScreenSaver", "org.freedesktop.ScreenSaver"},
			{"/ScreenSaver", "org.freedesktop.ScreenSaver"},
			{"/org/gnome/ScreenSaver", "org.gnome.ScreenSaver"},
			{"/org/cinnamon/ScreenSaver", "org.cinnamon.ScreenSaver"},
			{"/org/mate/ScreenSaver", "org.mate.ScreenSaver"},
			{"/org/xfce/ScreenSaver", "org.xfce.ScreenSaver"},
		};
		for (const auto &s : savers) {
			desktop.connect(QString(), s[0], s[1], "ActiveChanged",
					this, SLOT(screenSaverActiveChanged(bool)));
		}
	}
}

void SystemLockWatcher::stop()
{
	// The bus connections end with this object.
}

#else

void SystemLockWatcher::start(QWidget *window)
{
	Q_UNUSED(window);
}

void SystemLockWatcher::stop()
{
}

#endif

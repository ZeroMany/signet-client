#ifndef SYSTEMLOCKWATCHER_H
#define SYSTEMLOCKWATCHER_H

#include <QObject>

class QWidget;

//
// Tells the app when the computer locks its screen, switches to another
// user or goes to sleep, so the Signet can be locked at once instead of
// staying unlocked until the idle timer runs out.
//
//   Windows: session notifications (lock, switch user, remote disconnect)
//            and the power notification sent before sleep.
//   Mac:     the system's "screen is locked", "switched user" and
//            "will sleep" notifications.
//   Linux:   logind on the system bus (the session's Lock signal and
//            PrepareForSleep) and the desktop's screen saver on the session
//            bus (GNOME, KDE, Cinnamon, MATE and others that follow the
//            freedesktop.org ScreenSaver interface).
//
// Where none of these is available, nothing happens and the idle timer
// still locks the Signet.
//
class SystemLockWatcher : public QObject
{
	Q_OBJECT
public:
	enum Reason {
		ScreenLocked, // the screen locked, or another user took over
		Sleeping      // the computer is about to sleep or hibernate
	};
	// `window` is the app's main window. Windows sends its session
	// notifications to a window.
	explicit SystemLockWatcher(QWidget *window, QObject *parent = nullptr);
	~SystemLockWatcher() override;

	// Called by the platform code.
	void notify(Reason reason);

signals:
	void systemLocking(int reason);

private slots:
	// Linux: logind and screen-saver signals.
	void prepareForSleep(bool start);
	void sessionLock();
	void screenSaverActiveChanged(bool active);

private:
	void start(QWidget *window);
	void stop();
	void *m_platform;
};

#endif // SYSTEMLOCKWATCHER_H

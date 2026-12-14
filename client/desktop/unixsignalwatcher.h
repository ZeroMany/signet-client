#ifndef UNIXSIGNALWATCHER_H
#define UNIXSIGNALWATCHER_H

#include <QObject>

class QSocketNotifier;

//
// Turns Ctrl+C in a terminal (SIGINT), a plain "kill" (SIGTERM) and a
// closed terminal (SIGHUP) into a normal quit on macOS and Linux, so the
// app locks the device, clears the clipboard and saves its settings
// instead of dying on the spot.
//
// A signal handler may only do a few async-signal-safe things, so the
// handler just writes a byte to a socket and Qt picks it up in the event
// loop. A second signal while quitting stops the app at once, as usual.
//
class UnixSignalWatcher : public QObject
{
	Q_OBJECT
public:
	explicit UnixSignalWatcher(QObject *parent = nullptr);
	~UnixSignalWatcher();
signals:
	void quitRequested(int signal);
private slots:
	void readSignal();
private:
	QSocketNotifier *m_notifier;
	static void handler(int signal);
	static int s_fds[2];
};

#endif // UNIXSIGNALWATCHER_H

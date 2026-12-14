#include "unixsignalwatcher.h"

#include <QSocketNotifier>

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/socket.h>
#include <unistd.h>

int UnixSignalWatcher::s_fds[2] = {-1, -1};

static const int watchedSignals[] = {SIGINT, SIGTERM, SIGHUP};

UnixSignalWatcher::UnixSignalWatcher(QObject *parent) :
	QObject(parent),
	m_notifier(nullptr)
{
	if (::socketpair(AF_UNIX, SOCK_STREAM, 0, s_fds) != 0) {
		s_fds[0] = s_fds[1] = -1;
		return;
	}
	for (int fd : s_fds) {
		::fcntl(fd, F_SETFD, FD_CLOEXEC);
	}
	// Never let the handler block if the event loop is stuck.
	::fcntl(s_fds[1], F_SETFL, ::fcntl(s_fds[1], F_GETFL) | O_NONBLOCK);

	m_notifier = new QSocketNotifier(s_fds[0], QSocketNotifier::Read, this);
	connect(m_notifier, SIGNAL(activated(int)), this, SLOT(readSignal()));

	struct sigaction action;
	action.sa_handler = UnixSignalWatcher::handler;
	sigemptyset(&action.sa_mask);
	action.sa_flags = SA_RESTART;
	for (int sig : watchedSignals) {
		struct sigaction old;
		// A terminal that started us in the background with SIGINT
		// ignored (e.g. "signet &" in some shells) should keep it ignored.
		if (::sigaction(sig, nullptr, &old) == 0 && old.sa_handler == SIG_IGN && sig == SIGINT) {
			continue;
		}
		::sigaction(sig, &action, nullptr);
	}
}

UnixSignalWatcher::~UnixSignalWatcher()
{
	for (int sig : watchedSignals) {
		::signal(sig, SIG_DFL);
	}
	for (int &fd : s_fds) {
		if (fd >= 0) {
			::close(fd);
			fd = -1;
		}
	}
}

void UnixSignalWatcher::handler(int sig)
{
	// Only async-signal-safe calls in here.
	int savedErrno = errno;
	// The next one of these stops the app the normal way, so a hung
	// shutdown can still be ended with a second Ctrl+C.
	::signal(sig, SIG_DFL);
	unsigned char byte = static_cast<unsigned char>(sig);
	if (s_fds[1] >= 0) {
		ssize_t r = ::write(s_fds[1], &byte, 1);
		(void)r;
	}
	errno = savedErrno;
}

void UnixSignalWatcher::readSignal()
{
	unsigned char byte = 0;
	if (::read(s_fds[0], &byte, 1) == 1) {
		emit quitRequested(byte);
	}
}

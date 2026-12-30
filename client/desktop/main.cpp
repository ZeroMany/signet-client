#include "safeactions.h"
#include "signetapplication.h"
#include "theme.h"

#include "crypto/Crypto.h"

#include <QThread>
#include <QCommandLineParser>
#include <QPushButton>

#if defined(Q_OS_LINUX)
#include <sys/prctl.h>
#include <sys/resource.h>
#elif defined(Q_OS_MACOS)
#include <sys/resource.h>
#elif defined(Q_OS_WIN)
#include <windows.h>
#endif

// If the app crashes, don't let the system save or send a copy of its
// memory, which can hold passwords from the device.
static void disableCrashDumps()
{
#if defined(Q_OS_LINUX) || defined(Q_OS_MACOS)
	struct rlimit limit;
	limit.rlim_cur = 0;
	limit.rlim_max = 0;
	setrlimit(RLIMIT_CORE, &limit);
#endif
#if defined(Q_OS_LINUX)
	// Also stops other programs of the same user from reading our memory
	// with a debugger.
	prctl(PR_SET_DUMPABLE, 0, 0, 0, 0);
#endif
#if defined(Q_OS_WIN)
	SetErrorMode(GetErrorMode() | SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
	// Keep the heap (where passwords live) out of Windows Error Reporting
	// dumps. Looked up at run time so the build doesn't depend on werapi.h.
	typedef HRESULT (WINAPI *WerSetFlagsFn)(DWORD);
	HMODULE kernel = GetModuleHandleW(L"kernel32.dll");
	WerSetFlagsFn werSetFlags = kernel ? (WerSetFlagsFn)GetProcAddress(kernel, "WerSetFlags") : nullptr;
	if (werSetFlags) {
		werSetFlags(0x00000001 /* WER_FAULT_REPORTING_FLAG_NOHEAP */);
	}
#endif
}

int main(int argc, char **argv)
{
	disableCrashDumps();
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
	// Qt 5: the app scales itself (Theme::scale()). Qt 6 always scales
	// for the screen, so the app draws at its design size there.
	QCoreApplication::setAttribute(Qt::AA_DisableHighDpiScaling);
#endif
	SignetApplication *app = new SignetApplication(argc, argv);

	Crypto::init();

	if (app->isRunning()) {
		QIcon appIcon = Theme::appIcon();
		QMessageBox *box = new QMessageBox(QMessageBox::Information, "Signet Vibe",
						   "Signet Vibe is already open",
						   QMessageBox::NoButton,
						   nullptr,
						   Qt::WindowStaysOnTopHint);
		box->setInformativeText("Only one Signet Vibe can be open at a time. Go to the open one, or close it. "
					"If you close it, open Signet Vibe again yourself.");
		QPushButton *closeItButton = box->addButton("Close it", QMessageBox::RejectRole);
		QPushButton *switchButton = box->addButton("Go to the open one", QMessageBox::AcceptRole);
		box->setDefaultButton(switchButton);
		box->setWindowIcon(appIcon);
		box->exec();
		QAbstractButton *clickedButton = box->clickedButton();
		delete box;
		if (clickedButton == static_cast<QAbstractButton *>(closeItButton)) {
			// Closes both the open Signet Vibe and this one. Waits so it can say
			// so if the open one doesn't close.
			app->sendMessage("close");
			int i = 0;
			while(app->isRunning()) {
				QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
				i++;
				if (i > 200) {
					box = new QMessageBox(QMessageBox::Information, "Signet Vibe",
                                  "The open Signet Vibe didn\u2019t close",
                                  QMessageBox::Ok,
                                  nullptr,
                                  Qt::WindowStaysOnTopHint);
					box->setInformativeText("Close it yourself, then open Signet Vibe again.");
					box->exec();
					delete box;
					break;
				}
				QThread::usleep(100000);
			}
		} else {
			app->sendMessage("open");
		}
		// Qt 6.12 crashes on the way out if the app object is still there.
		delete app;
		return 0;
	}

	QCommandLineParser parser;
	parser.addHelpOption();
#ifdef Q_OS_UNIX
	QCommandLineOption startInTrayOption("start-in-systray", "Start application minimized in the system tray");
	parser.addOption(startInTrayOption);
#endif
	parser.process(*app);

#ifdef Q_OS_UNIX
	bool startInTray = parser.isSet(startInTrayOption);
#else
	bool startInTray = false;
#endif

	app->setQuitOnLastWindowClosed(false);

	app->init(startInTray);
	app->exec();
	SafeActions::clearClipboard();

	signetdev_deinitialize_api();

	delete app;

	return 0;
}

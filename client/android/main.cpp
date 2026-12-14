#include <QQmlApplicationEngine>
#include <QUrl>

#include "signetapplication.h"
#include "phonesecurity.h"

int main(int argc, char *argv[])
{
	// If the app crashes, don't let the system save a copy of its memory,
	// which can hold passwords from the device.
	PhoneSecurity::disableCrashDumps();
	QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);

	SignetApplication app(argc, argv);

	app.qmlEngine().load(QUrl(QStringLiteral("qrc:/main.qml")));
	if (app.qmlEngine().rootObjects().isEmpty())
		return -1;

	app.init(false);

	int rc = app.exec();
	// Don't leave a password on the clipboard after the app closes.
	PhoneSecurity::clearClipboard();
	return rc;
}

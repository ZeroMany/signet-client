#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QUrl>

#include "signetapplication.h"
#include "phoneicons.h"
#include "phonesecurity.h"
#include "phoneui.h"

int main(int argc, char *argv[])
{
	// If the app crashes, don't let the system save a copy of its memory,
	// which can hold passwords from the device.
	PhoneSecurity::disableCrashDumps();
	// (Qt 6 always scales the screens to the phone's pixel density.)

	SignetApplication app(argc, argv);

	// The look (theme, accent) and the phone's NFC, for every screen; and
	// the icons, drawn in the theme's colors.
	PhoneUi *phoneUi = new PhoneUi(&app);
	app.qmlEngine().rootContext()->setContextProperty("phoneUi", phoneUi);
	app.qmlEngine().addImageProvider("icon", new PhoneIconProvider());

	app.qmlEngine().load(QUrl(QStringLiteral("qrc:/main.qml")));
	if (app.qmlEngine().rootObjects().isEmpty())
		return -1;

	app.init(false);

	int rc = app.exec();
	// Don't leave a password on the clipboard after the app closes.
	PhoneSecurity::clearClipboard();
	return rc;
}

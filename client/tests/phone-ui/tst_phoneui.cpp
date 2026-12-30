// Tests for the Android app's screens, run on a computer (see
// phone_ui_tests.pro). The screens get pretend accounts and a pretend
// phone; nothing talks to a Signet.

#include <QtTest>

#include <QDir>
#include <QGuiApplication>
#include <QImage>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlExpression>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>

#include "phoneentrymodel.h"
#include "phoneicons.h"
#include "phoneui.h"

namespace {

// Every QML warning while a screen is open counts as a failure.
QStringList g_warnings;
QtMessageHandler g_previousHandler = nullptr;

void messageHandler(QtMsgType type, const QMessageLogContext &context, const QString &msg)
{
	if (type == QtWarningMsg || type == QtCriticalMsg || type == QtFatalMsg) {
		// Offscreen test runs can't make an OpenGL context for some
		// effects; that's the test machine, not the screens.
		if (!msg.contains("QOpenGLContext") && !msg.contains("propagateSizeHints") &&
		    !msg.contains("This plugin does not support")) {
			g_warnings.append(msg);
		}
	}
	if (g_previousHandler) {
		g_previousHandler(type, context, msg);
	}
}

QVector<PhoneEntry> sampleEntries()
{
	struct Row {
		int uid;
		const char *title, *user, *url, *folder;
	};
	static const Row rows[] = {
		{1, "Amazon", "you@example.com", "https://www.amazon.com", "Shopping"},
		{2, "Chase", "yourname88", "chase.com", "Finance"},
		{3, "Dropbox", "you@example.com", "https://dropbox.com/login", "Personal"},
		{4, "GitHub", "yourname", "https://github.com", "Work"},
		{5, "IKEA", "you@example.com", "ikea.com", "Shopping"},
		{6, "Netflix", "you@example.com", "netflix.com", "Personal"},
		{7, "PayPal", "you@example.com", "paypal.com", "Finance"},
		{8, "Proton Mail", "you@example.com", "proton.me", "Personal"},
		{9, "Reddit", "yourname", "reddit.com", "Personal"},
		{10, "Spotify", "yourname", "spotify.com", "Personal"},
		{11, "Steam", "yourname", "store.steampowered.com", "Games"},
		{12, "Home router", "admin", "192.168.1.1", "Home"},
		{13, "Airbnb", "you@example.com", "airbnb.com", "Travel"},
		{14, "Work email", "you@company.example", "outlook.office.com", "Work"}
	};
	QVector<PhoneEntry> list;
	for (const Row &r : rows) {
		PhoneEntry e;
		e.uid = r.uid;
		e.title = r.title;
		e.user = r.user;
		e.url = r.url;
		e.folder = r.folder;
		list.append(e);
	}
	return list;
}

// One screen in one state: the QML file, and what to call on it.
struct Scene {
	QString name;
	QString file;
	QString script;
	bool light;
	int nfcState;
};

QList<Scene> scenes()
{
	const QString hw = "setHardwareKey(true, 1); ";
	const QString typed = "password.text = 'correct horse battery'; ";
	QList<Scene> s;
	for (int pass = 0; pass < 2; pass++) {
		bool light = pass == 1;
		QString t = light ? "-light" : "";
		s.append({"plug-in" + t, "no_device.qml", "", light, 0});
		s.append({"connecting" + t, "connecting.qml", "", light, 0});
		s.append({"not-set-up" + t, "uninitialized.qml", "", light, 0});
		s.append({"unlock" + t, "login.qml", hw + typed, light, 0});
		s.append({"unlock-no-key" + t, "login.qml", "setHardwareKey(false, 0); " + typed, light, 0});
		s.append({"unlock-wrong-password" + t, "login.qml",
			  hw + "loginFailed('Incorrect password, or not the right YubiKey or recovery secret.', '')", light, 0});
		s.append({"unlock-empty" + t, "login.qml", hw + "unlock()", light, 0});
		s.append({"unlock-nfc-off" + t, "login.qml", hw + typed, light, PhoneUi::NfcOff});
		s.append({"unlock-nfc-off-tapped" + t, "login.qml", hw + typed + "unlock()", light, PhoneUi::NfcOff});
		s.append({"unlock-no-nfc" + t, "login.qml", hw + typed, light, PhoneUi::NfcMissing});
		s.append({"unlock-recovery" + t, "login.qml", hw + typed + "useRecovery = true", light, 0});
		s.append({"unlock-locked-note" + t, "login.qml",
			  hw + "setLockNote('The phone was locked, so your Signet locked too. Unlock it again to see your accounts.', 0)",
			  light, 0});
		s.append({"unlock-busy" + t, "login.qml", hw + "setBusy(true, 'Unlocking…')", light, 0});
		s.append({"yubikey-tap" + t, "login.qml", hw + "setBusy(true, ''); showTouchPrompt("
			  "'Hold it flat against the back of the phone, near the top, until the phone buzzes (slot 1). "
			  "Keep the Signet plugged in.', false)", light, 0});
		s.append({"signet-button-unlock" + t, "login.qml", hw + "setBusy(true, ''); showButtonPrompt(); "
			  "setButtonSeconds(7, 0)", light, 0});
		s.append({"loading" + t, "loading_entries.qml",
			  "loadingProgress.to = 25; loadingProgress.value = 16", light, 0});
		s.append({"accounts" + t, "unlocked.qml", "", light, 0});
		s.append({"accounts-chips-scrolled" + t, "unlocked.qml", "chips.contentX = 200", light, 0});
		s.append({"accounts-one-folder" + t, "unlocked.qml", "entryModel.folder = 'Personal'", light, 0});
		s.append({"accounts-search" + t, "unlocked.qml", "search.text = 'you@'", light, 0});
		s.append({"accounts-no-results" + t, "unlocked.qml", "search.text = 'bank'", light, 0});
		s.append({"account-details" + t, "unlocked.qml", "openDetail(4)", light, 0});
		s.append({"signet-button-copy" + t, "unlocked.qml", "showButtonPrompt(4, 'GitHub'); setButtonSeconds(7, 0)",
			  light, 0});
		s.append({"password-copied" + t, "unlocked.qml", "passwordCopied(4, 24)", light, 0});
		s.append({"username-copied" + t, "unlocked.qml", "usernameCopied(4, 'GitHub')", light, 0});
		s.append({"button-not-pressed" + t, "unlocked.qml", "notPressed(4, 'GitHub')", light, 0});
		s.append({"note" + t, "unlocked.qml",
			  "showNote('2 entries couldn’t be read and are not shown. They were left untouched on the Signet.', true)",
			  light, 0});
		s.append({"settings" + t, "unlocked.qml", "settingsOpen = true", light, 0});
		s.append({"settings-screenshots-allowed" + t, "unlocked.qml",
			  "phoneUi.blockScreenshots = false; settingsOpen = true", light, 0});
	}
	return s;
}

class Phone
{
public:
	Phone() :
		ui(new PhoneUi()),
		entries(new PhoneEntryModel()),
		folders(new PhoneFolderModel())
	{
		engine.rootContext()->setContextProperty("phoneUi", ui);
		engine.rootContext()->setContextProperty("entryModel", entries);
		engine.rootContext()->setContextProperty("folderModel", folders);
		engine.addImageProvider("icon", new PhoneIconProvider());
		ui->setDeviceName("Signet");
		ui->setTestState(PhoneUi::NfcReady, true);
		engine.load(QUrl("qrc:/main.qml"));
		window = engine.rootObjects().isEmpty() ? nullptr :
			 qobject_cast<QQuickWindow *>(engine.rootObjects().first());
		loader = window ? window->findChild<QObject *>("mainLoader") : nullptr;
	}
	~Phone()
	{
		engine.clearComponentCache();
	}

	// Opens the scene. Returns the screen's root item.
	QQuickItem *open(const Scene &scene)
	{
		ui->setThemeMode(scene.light ? "light" : "dark");
		ui->setBlockScreenshots(true);
		ui->setTestState(scene.nfcState, true);
		entries->setEntries(sampleEntries());
		folders->setEntries(sampleEntries());
		loader->setProperty("source", QUrl());
		QCoreApplication::processEvents();
		loader->setProperty("source", QUrl("qrc:/" + scene.file));
		QQuickItem *item = loader->property("item").value<QQuickItem *>();
		if (item && !scene.script.isEmpty()) {
			QQmlExpression expr(qmlContext(item), item, scene.script);
			expr.evaluate();
			if (expr.hasError()) {
				g_warnings.append(scene.name + ": " + expr.error().toString());
			}
		}
		// Let sheets slide in and pictures load.
		QTest::qWait(700);
		return item;
	}

	QQmlApplicationEngine engine;
	PhoneUi *ui;
	PhoneEntryModel *entries;
	PhoneFolderModel *folders;
	QQuickWindow *window;
	QObject *loader;
};

}

class TestPhoneUi : public QObject
{
	Q_OBJECT
private slots:
	void initTestCase();
	void searchAndFolders();
	void sortsLikeTheDesktop();
	void tilesMatchTheDesktop();
	void foldersAllFirst();
	void clearWipes();
	void icons();
	void accents();
	void everyScreenLoads();
	void lightAndDark();
	void plainTextNames();
	void screenshotSwitch();
private:
	QTemporaryDir m_config;
};

void TestPhoneUi::initTestCase()
{
	// Settings go to a folder that's thrown away.
	qputenv("XDG_CONFIG_HOME", m_config.path().toUtf8());
	g_previousHandler = qInstallMessageHandler(messageHandler);
}

void TestPhoneUi::searchAndFolders()
{
	PhoneEntryModel m;
	m.setEntries(sampleEntries());
	QCOMPARE(m.total(), 14);
	QCOMPARE(m.count(), 14);
	// By folder
	m.setFolder("Personal");
	QCOMPARE(m.count(), 5);
	m.setFolder("");
	// Names, usernames, websites and folders, any case
	m.setQuery("git");
	QCOMPARE(m.count(), 1);
	QCOMPARE(m.data(m.index(0), PhoneEntryModel::TitleRole).toString(), QString("GitHub"));
	m.setQuery("ADMIN");
	QCOMPARE(m.count(), 1);
	m.setQuery("steampowered");
	QCOMPARE(m.count(), 1);
	m.setQuery("travel");
	QCOMPARE(m.count(), 1);
	m.setQuery("  you@company  ");
	QCOMPARE(m.count(), 1);
	// Search inside a folder
	m.setFolder("Personal");
	m.setQuery("you@");
	QCOMPARE(m.count(), 3);
	m.setQuery("bank");
	QCOMPARE(m.count(), 0);
	// The row's details
	m.setFolder("");
	m.setQuery("amazon");
	QCOMPARE(m.data(m.index(0), PhoneEntryModel::SiteRole).toString(), QString("amazon.com"));
	QCOMPARE(m.data(m.index(0), PhoneEntryModel::SubRole).toString(), QString::fromUtf8("you@example.com · amazon.com"));
	QCOMPARE(m.data(m.index(0), PhoneEntryModel::LetterRole).toString(), QString("A"));
	QVariantMap d = m.get(1);
	QCOMPARE(d.value("title").toString(), QString("Amazon"));
	QCOMPARE(d.value("folder").toString(), QString("Shopping"));
	QVERIFY(m.get(999).isEmpty());
}

void TestPhoneUi::sortsLikeTheDesktop()
{
	PhoneEntryModel m;
	m.setEntries(sampleEntries());
	QStringList titles;
	for (int i = 0; i < m.count(); i++) {
		titles.append(m.data(m.index(i), PhoneEntryModel::TitleRole).toString());
	}
	QStringList sorted = titles;
	std::sort(sorted.begin(), sorted.end(), [](const QString &a, const QString &b) {
		return QString::localeAwareCompare(a.toLower(), b.toLower()) < 0;
	});
	QCOMPARE(titles, sorted);
}

void TestPhoneUi::tilesMatchTheDesktop()
{
	// desktop/entrylist.cpp: letterColor and the first letter or digit.
	static const char *colors[] = {
		"#7FB2FF", "#F28DB2", "#7DD37F", "#F4A261",
		"#A99BFF", "#5FD4C4", "#E3B65C", "#D59BF6"
	};
	QString title = "GitHub";
	QCOMPARE(PhoneEntryModel::letterColor(title), QColor(colors[qHash(title.toLower()) % 8]));
	QCOMPARE(PhoneEntryModel::letterOf("  (my) bank"), QString("M"));
	QCOMPARE(PhoneEntryModel::letterOf("***"), QString("?"));
	QCOMPARE(PhoneEntryModel::siteOf("https://www.example.com/a"), QString("example.com"));
	QCOMPARE(PhoneEntryModel::siteOf(""), QString());
}

void TestPhoneUi::foldersAllFirst()
{
	PhoneFolderModel f;
	f.setEntries(sampleEntries());
	// All, then Finance Games Home Personal Shopping Travel Work.
	QCOMPARE(f.count(), 8);
	QCOMPARE(f.data(f.index(0), PhoneFolderModel::NameRole).toString(), QString());
	QCOMPARE(f.data(f.index(0), PhoneFolderModel::LabelRole).toString(), QString("All"));
	QCOMPARE(f.data(f.index(0), PhoneFolderModel::CountRole).toInt(), 14);
	QCOMPARE(f.data(f.index(1), PhoneFolderModel::NameRole).toString(), QString("Finance"));
	QCOMPARE(f.data(f.index(4), PhoneFolderModel::NameRole).toString(), QString("Personal"));
	QCOMPARE(f.data(f.index(4), PhoneFolderModel::CountRole).toInt(), 5);
	QCOMPARE(f.data(f.index(7), PhoneFolderModel::NameRole).toString(), QString("Work"));
}

void TestPhoneUi::clearWipes()
{
	PhoneEntryModel m;
	m.setEntries(sampleEntries());
	m.setQuery("git");
	m.clear();
	QCOMPARE(m.total(), 0);
	QCOMPARE(m.count(), 0);
	QCOMPARE(m.query(), QString());
	QVERIFY(m.find(4) == nullptr);
}

void TestPhoneUi::icons()
{
	PhoneIconProvider p;
	const QStringList names = {"user", "check", "tap", "lock", "sliders", "search", "close", "chevron-right",
				   "chevron-left", "eye", "eye-off", "alert", "mark", "nfc-off", "yubikey", "external", "copy"};
	for (const QString &name : names) {
		QVERIFY2(PhoneIconProvider::hasIcon(name), qPrintable(name));
		QSize size;
		QImage img = p.requestImage(name + "/E8EAEE", &size, QSize(48, 48));
		QCOMPARE(size, QSize(48, 48));
		// Something was drawn.
		bool any = false;
		for (int y = 0; y < img.height() && !any; y++) {
			for (int x = 0; x < img.width() && !any; x++) {
				any = qAlpha(img.pixel(x, y)) > 0;
			}
		}
		QVERIFY2(any, qPrintable(name));
	}
	// Pictures keep their shape.
	QSize size;
	QImage plug = p.requestImage("plug/1A1E24/3A414B/0E1013/A4ABB6/3A414B/63D297/E3B65C", &size, QSize(600, 600));
	QCOMPARE(size, QSize(600, 352));
	QVERIFY(!plug.isNull());
	// The colors are used.
	QImage press = p.requestImage("press/A4ABB6/3A414B/E3B65C", &size, QSize(300, 380));
	QCOMPARE(QColor(press.pixel(150, 240)).name(), QString("#e3b65c"));
	// The app's icon keeps its own.
	QImage brand = p.requestImage("brand", &size, QSize(64, 64));
	QCOMPARE(QColor(brand.pixel(4, 32)).name(), QString("#28762a"));
	QVERIFY(PhoneIconProvider::svgFor("nope", QStringList()).isEmpty());
}

void TestPhoneUi::accents()
{
	// A new install starts with the icon's green, and still has it later.
	QSettings settings("nthdimtech", "signet-phone");
	settings.clear();
	settings.sync();
	QCOMPARE(PhoneUi().accent(), QString("#28762A"));
	QCOMPARE(PhoneUi().accent(), QString("#28762A"));
	// One from before that never picked a color keeps gold.
	settings.clear();
	settings.setValue("phone/theme", "dark");
	settings.sync();
	QCOMPARE(PhoneUi().accent(), QString("#E3B65C"));

	PhoneUi ui;
	QCOMPARE(ui.accentChoices().size(), 13);
	QCOMPARE(ui.accentNames().size(), 13);
	QSignalSpy spy(&ui, SIGNAL(lookChanged()));
	ui.setAccent("#a99bff");
	QCOMPARE(ui.accent(), QString("#A99BFF"));
	ui.setAccent("#123456"); // not one of them
	QCOMPARE(ui.accent(), QString("#A99BFF"));
	ui.setThemeMode("light");
	QVERIFY(ui.light());
	ui.setThemeMode("system");
	ui.setTestState(PhoneUi::NfcReady, false);
	QVERIFY(ui.light());
	ui.setTestState(PhoneUi::NfcReady, true);
	QVERIFY(!ui.light());
	ui.setThemeMode("nonsense");
	QCOMPARE(ui.themeMode(), QString("dark"));
	QVERIFY(spy.count() >= 3);
	// Kept on the phone: a new one reads it back.
	PhoneUi again;
	QCOMPARE(again.accent(), QString("#A99BFF"));
	QCOMPARE(again.themeMode(), QString("dark"));
	ui.setAccent("#28762A");
	QVERIFY(ui.versionText().contains(QString::number(SIGNET_VERSION_MAJOR)));
}

void TestPhoneUi::everyScreenLoads()
{
	Phone phone;
	QVERIFY(phone.window);
	QVERIFY(phone.loader);
	for (const Scene &scene : scenes()) {
		g_warnings.clear();
		QQuickItem *item = phone.open(scene);
		QVERIFY2(item, qPrintable(scene.name));
		QVERIFY2(g_warnings.isEmpty(), qPrintable(scene.name + ":\n" + g_warnings.join("\n")));
	}
}

void TestPhoneUi::lightAndDark()
{
	Phone phone;
	Scene dark{"accounts", "unlocked.qml", "", false, 0};
	phone.open(dark);
	QImage a = phone.window->grabWindow();
	Scene light{"accounts-light", "unlocked.qml", "", true, 0};
	phone.open(light);
	QImage b = phone.window->grabWindow();
	if (a.isNull() || b.isNull()) {
		QSKIP("This platform can't take pictures of the window (run it under xvfb-run to check colors)");
	}
	// The window color follows the theme.
	QCOMPARE(QColor(a.pixel(2, a.height() - 2)).name(), QString("#0e1013"));
	QCOMPARE(QColor(b.pixel(2, b.height() - 2)).name(), QString("#f5f6f8"));
}

void TestPhoneUi::plainTextNames()
{
	// A name from the Signet with tags in it is shown as written.
	Phone phone;
	Scene s{"search", "unlocked.qml", "", false, 0};
	phone.open(s);
	QVector<PhoneEntry> entries = sampleEntries();
	PhoneEntry tagged;
	tagged.uid = 99;
	tagged.title = "<b>Not bold</b>";
	entries.append(tagged);
	phone.entries->setEntries(entries);
	phone.entries->setQuery("Not bold");
	QTest::qWait(200);
	QQuickItem *item = phone.loader->property("item").value<QQuickItem *>();
	QVERIFY(item);
	QList<QQuickItem *> todo = item->childItems();
	bool found = false;
	while (!todo.isEmpty()) {
		QQuickItem *i = todo.takeFirst();
		todo.append(i->childItems());
		if (i->property("text").toString() == "<b>Not bold</b>") {
			QCOMPARE(i->property("textFormat").toInt(), 0); // Text.PlainText
			found = true;
		}
	}
	QVERIFY(found);
}

void TestPhoneUi::screenshotSwitch()
{
	// Blocked unless the user allows screenshots, and kept on the phone.
	{
		PhoneUi fresh;
		QVERIFY(fresh.blockScreenshots());
	}
	Phone phone;
	Scene s{"settings", "unlocked.qml", "settingsOpen = true", false, 0};
	QQuickItem *item = phone.open(s);
	QVERIFY(item);
	QObject *toggle = item->findChild<QObject *>("screenshotSwitch");
	QVERIFY(toggle);
	QVERIFY(toggle->property("on").toBool());
	QSignalSpy spy(phone.ui, SIGNAL(blockScreenshotsChanged()));
	QVERIFY(QMetaObject::invokeMethod(toggle, "clicked"));
	QCOMPARE(spy.count(), 1);
	QVERIFY(!phone.ui->blockScreenshots());
	QVERIFY(!toggle->property("on").toBool());
	{
		PhoneUi again;
		QVERIFY(!again.blockScreenshots());
	}
	QVERIFY(QMetaObject::invokeMethod(toggle, "clicked"));
	QVERIFY(phone.ui->blockScreenshots());
	PhoneUi last;
	QVERIFY(last.blockScreenshots());
}

// --shots DIR: a picture of every scene, for reviewing the screens.
static int takeShots(const QString &dir)
{
	QTemporaryDir config;
	qputenv("XDG_CONFIG_HOME", config.path().toUtf8());
	QDir().mkpath(dir);
	Phone phone;
	if (!phone.window) {
		return 1;
	}
	g_previousHandler = qInstallMessageHandler(messageHandler);
	int failures = 0;
	for (const Scene &scene : scenes()) {
		g_warnings.clear();
		phone.open(scene);
		QImage img = phone.window->grabWindow();
		QString path = dir + "/" + scene.name + ".png";
		if (img.isNull() || !img.save(path)) {
			qInfo("%s: couldn't save a picture (visible %d, exposed %d, %dx%d)", qPrintable(scene.name),
			      phone.window->isVisible(), phone.window->isExposed(), phone.window->width(), phone.window->height());
			failures++;
		}
		if (!g_warnings.isEmpty()) {
			qInfo("%s: %s", qPrintable(scene.name), qPrintable(g_warnings.join(" | ")));
			failures++;
		}
	}
	return failures ? 1 : 0;
}

int main(int argc, char *argv[])
{
	// No screen and no graphics card needed: draw in memory, in software.
	if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) {
		qputenv("QT_QPA_PLATFORM", "offscreen");
	}
	if (qEnvironmentVariableIsEmpty("QT_QUICK_BACKEND")) {
		QQuickWindow::setGraphicsApi(QSGRendererInterface::Software);
	}
	QGuiApplication app(argc, argv);
	QStringList args = app.arguments();
	int shots = args.indexOf("--shots");
	if (shots > 0 && shots + 1 < args.size()) {
		return takeShots(args.at(shots + 1));
	}
	TestPhoneUi tc;
	QTEST_SET_MAIN_SOURCE_PATH
	return QTest::qExec(&tc, argc, argv);
}

#include "tst_phoneui.moc"

#include "phoneui.h"

#include <QGuiApplication>
#include <QScopedPointer>
#include <QSettings>

#ifdef Q_OS_ANDROID
#include <QJniEnvironment>
#include <QJniObject>
#include <QStyleHints>
#endif

namespace {

// The same accents as the desktop app (desktop/theme.cpp). The first, the
// green of the app's icon, is the default in new installs.
const char *const ACCENTS[][2] = {
	{"#28762A", "Vibe green"},
	{"#E3B65C", "Gold"}, {"#F4A261", "Apricot"}, {"#F28DB2", "Pink"}, {"#D59BF6", "Orchid"},
	{"#A99BFF", "Violet"}, {"#7FB2FF", "Blue"}, {"#5CC8F0", "Sky"}, {"#5FD4C4", "Teal"},
	{"#7DD37F", "Green"}, {"#C2D86A", "Lime"}, {"#D8C3A5", "Sand"}, {"#C9CED6", "Silver"}
};
const int ACCENT_COUNT = sizeof(ACCENTS) / sizeof(ACCENTS[0]);

// The default before 1.0 Beta 10.
const char OLD_ACCENT[] = "#E3B65C";

// Kept on this phone only.
QSettings *openSettings()
{
	return new QSettings("nthdimtech", "signet-phone");
}

// The window colors of the two looks (phone screens' Theme.qml), for
// Android's status and navigation bars.
const unsigned int DARK_WINDOW = 0xFF0E1013;
const unsigned int LIGHT_WINDOW = 0xFFF5F6F8;

#ifdef Q_OS_ANDROID
const char *ACTIVITY_CLASS = "com/nthdimtech/SignetActivity";
const char *NFC_CLASS = "com/nthdimtech/YubiKeyNfc";
const char *USB_CLASS = "com/nthdimtech/YubiKeyUsb";

void clearException()
{
	QJniEnvironment env;
	if (env->ExceptionCheck()) {
		env->ExceptionClear();
	}
}
#endif

bool phoneIsDark()
{
#ifdef Q_OS_ANDROID
	jboolean dark = QJniObject::callStaticMethod<jboolean>(ACTIVITY_CLASS, "isNightMode", "()Z");
	clearException();
	return dark;
#else
	return true;
#endif
}

// The app was updated since it was first installed, rather than being new.
bool wasUpdated()
{
#ifdef Q_OS_ANDROID
	QJniObject context = QNativeInterface::QAndroidApplication::context();
	QJniObject manager = context.callObjectMethod("getPackageManager", "()Landroid/content/pm/PackageManager;");
	QJniObject name = context.callObjectMethod("getPackageName", "()Ljava/lang/String;");
	QJniObject info;
	if (manager.isValid() && name.isValid()) {
		info = manager.callObjectMethod("getPackageInfo", "(Ljava/lang/String;I)Landroid/content/pm/PackageInfo;",
						name.object<jstring>(), jint(0));
	}
	clearException();
	return info.isValid() && info.getField<jlong>("firstInstallTime") != info.getField<jlong>("lastUpdateTime");
#else
	return false;
#endif
}

int phoneNfcState()
{
#ifdef Q_OS_ANDROID
	// A YubiKey plugged in over USB (through a hub) works without NFC.
	jboolean usb = QJniObject::callStaticMethod<jboolean>(USB_CLASS, "isPluggedIn", "()Z");
	clearException();
	if (usb) {
		return PhoneUi::NfcReady;
	}
	jint state = QJniObject::callStaticMethod<jint>(NFC_CLASS, "state", "()I");
	clearException();
	// Same numbers as YubiKeyNfc.START_*.
	switch (state) {
	case 1:
		return PhoneUi::NfcMissing;
	case 2:
		return PhoneUi::NfcOff;
	default:
		return PhoneUi::NfcReady;
	}
#else
	return PhoneUi::NfcReady;
#endif
}

}

PhoneUi::PhoneUi(QObject *parent) :
	QObject(parent),
	m_systemDark(true),
	m_nfcState(NfcReady),
	m_watchNfc(false),
	m_testing(false),
	m_blockScreenshots(true)
{
	QScopedPointer<QSettings> settings(openSettings());
	if (!settings->contains("phone/accent")) {
		// Never picked. An install from before 1.0 Beta 10 keeps the gold
		// it had; only a new one starts with green. Written down now, so a
		// new install isn't taken for an old one after its next update.
		bool newInstall = settings->allKeys().isEmpty() && !wasUpdated();
		settings->setValue("phone/accent", newInstall ? ACCENTS[0][0] : OLD_ACCENT);
	}
	m_themeMode = settings->value("phone/theme", "dark").toString();
	if (m_themeMode != "system" && m_themeMode != "light") {
		m_themeMode = "dark";
	}
	m_accent = settings->value("phone/accent", ACCENTS[0][0]).toString();
	if (!accentChoices().contains(m_accent, Qt::CaseInsensitive)) {
		m_accent = ACCENTS[0][0];
	}
	m_blockScreenshots = settings->value("phone/blockScreenshots", true).toBool();
	m_systemDark = phoneIsDark();

	// Dark mode and NFC can be changed in the phone's settings while the
	// app is open, so look again now and then (cheap calls) while it's in
	// front.
	m_poll.setInterval(1000);
	connect(&m_poll, SIGNAL(timeout()), this, SLOT(poll()));
	m_poll.start();
	connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
		if (state == Qt::ApplicationActive) {
			m_poll.start();
			refresh();
		} else {
			m_poll.stop();
		}
	});
	applySystemBars();
	applyScreenshotBlock();
}

void PhoneUi::setThemeMode(const QString &mode)
{
	QString m = (mode == "system" || mode == "light") ? mode : QString("dark");
	if (m == m_themeMode) {
		return;
	}
	m_themeMode = m;
	QScopedPointer<QSettings>(openSettings())->setValue("phone/theme", m_themeMode);
	emit lookChanged();
	applySystemBars();
}

void PhoneUi::setAccent(const QString &accent)
{
	QString match;
	for (int i = 0; i < ACCENT_COUNT; i++) {
		if (accent.compare(ACCENTS[i][0], Qt::CaseInsensitive) == 0) {
			match = ACCENTS[i][0];
		}
	}
	if (match.isEmpty() || match == m_accent) {
		return;
	}
	m_accent = match;
	QScopedPointer<QSettings>(openSettings())->setValue("phone/accent", m_accent);
	emit lookChanged();
}

void PhoneUi::setBlockScreenshots(bool block)
{
	if (block == m_blockScreenshots) {
		return;
	}
	m_blockScreenshots = block;
	QScopedPointer<QSettings>(openSettings())->setValue("phone/blockScreenshots", m_blockScreenshots);
	emit blockScreenshotsChanged();
	applyScreenshotBlock();
}

bool PhoneUi::light() const
{
	if (m_themeMode == "system") {
		return !m_systemDark;
	}
	return m_themeMode == "light";
}

QStringList PhoneUi::accentChoices() const
{
	QStringList list;
	for (int i = 0; i < ACCENT_COUNT; i++) {
		list.append(ACCENTS[i][0]);
	}
	return list;
}

QStringList PhoneUi::accentNames() const
{
	QStringList list;
	for (int i = 0; i < ACCENT_COUNT; i++) {
		list.append(ACCENTS[i][1]);
	}
	return list;
}

void PhoneUi::setWatchNfc(bool watch)
{
	if (watch == m_watchNfc) {
		return;
	}
	m_watchNfc = watch;
	emit watchNfcChanged();
	if (m_watchNfc) {
		poll();
	}
}

QString PhoneUi::versionText() const
{
	// As SignetApplication::versionText(), from version.pri: "1.0 Beta 1".
	QString text = QString::number(SIGNET_VERSION_MAJOR) + "." + QString::number(SIGNET_VERSION_MINOR);
	if (SIGNET_VERSION_ALPHA > 0) {
		return text + " Alpha " + QString::number(SIGNET_VERSION_ALPHA);
	}
	if (SIGNET_VERSION_BETA > 0) {
		return text + " Beta " + QString::number(SIGNET_VERSION_BETA);
	}
	return text + "." + QString::number(SIGNET_VERSION_PATCH);
}

void PhoneUi::setDeviceName(const QString &name)
{
	if (name != m_deviceName) {
		m_deviceName = name;
		emit deviceNameChanged();
	}
}

void PhoneUi::setTestState(int nfcState, bool systemDark)
{
	m_testing = true;
	bool wasLight = light();
	m_systemDark = systemDark;
	if (light() != wasLight) {
		emit lookChanged();
	}
	if (nfcState != m_nfcState) {
		m_nfcState = nfcState;
		emit nfcStateChanged();
	}
}

void PhoneUi::openNfcSettings()
{
#ifdef Q_OS_ANDROID
	QJniObject::callStaticMethod<void>(ACTIVITY_CLASS, "openNfcSettings", "()V");
	clearException();
#endif
}

void PhoneUi::refresh()
{
	if (m_testing) {
		return;
	}
	bool wasLight = light();
	m_systemDark = phoneIsDark();
	if (light() != wasLight) {
		emit lookChanged();
		applySystemBars();
	}
	if (m_watchNfc) {
		int state = phoneNfcState();
		if (state != m_nfcState) {
			m_nfcState = state;
			emit nfcStateChanged();
		}
	}
}

void PhoneUi::poll()
{
	refresh();
}

void PhoneUi::applySystemBars()
{
#ifdef Q_OS_ANDROID
	bool isLight = light();
	// Tell Qt the app's look too. Otherwise Qt sets the bars' icons to the
	// phone's own dark mode whenever that changes.
	QGuiApplication::styleHints()->setColorScheme(isLight ? Qt::ColorScheme::Light : Qt::ColorScheme::Dark);
	jint color = (jint)(isLight ? LIGHT_WINDOW : DARK_WINDOW);
	QJniObject::callStaticMethod<void>(ACTIVITY_CLASS, "setBarColors", "(IZ)V", color, (jboolean)isLight);
	clearException();
#else
	Q_UNUSED(DARK_WINDOW);
	Q_UNUSED(LIGHT_WINDOW);
#endif
}

// The activity blocks screenshots from the moment it starts (before the
// first screen is drawn), so this only matters when the user allows them.
void PhoneUi::applyScreenshotBlock()
{
#ifdef Q_OS_ANDROID
	QJniObject::callStaticMethod<void>(ACTIVITY_CLASS, "setScreenshotsBlocked", "(Z)V",
					   (jboolean)m_blockScreenshots);
	clearException();
#endif
}

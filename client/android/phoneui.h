#ifndef PHONEUI_H
#define PHONEUI_H

// What the phone screens need from the phone itself, as "phoneUi" in QML:
// - the look: theme (System, Dark or Light) and accent color, kept on this
//   phone only (the phone and the computer don't share settings);
// - whether other apps and Android may capture the screen (screenshots,
//   screen recording, the picture in the recent-apps list): blocked
//   unless the user allows it in Settings;
// - whether NFC is on, for the YubiKey, and a way to open Android's NFC
//   settings;
// - the app's version and the name of the plugged-in Signet.
//
// On a computer (the screen tests) the phone-only parts answer as a phone
// with NFC switched on would.

#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>

class PhoneUi : public QObject
{
	Q_OBJECT
	// "system", "dark" or "light"
	Q_PROPERTY(QString themeMode READ themeMode WRITE setThemeMode NOTIFY lookChanged)
	// The chosen accent, one of accentChoices, like "#E3B65C". The screens
	// darken it for the light theme.
	Q_PROPERTY(QString accent READ accent WRITE setAccent NOTIFY lookChanged)
	// Whether the screens are light now (the theme, or the phone's own
	// setting for System).
	Q_PROPERTY(bool light READ light NOTIFY lookChanged)
	Q_PROPERTY(QStringList accentChoices READ accentChoices CONSTANT)
	Q_PROPERTY(QStringList accentNames READ accentNames CONSTANT)
	// NfcReady, NfcMissing or NfcOff. Only checked while watchNfc is set.
	Q_PROPERTY(int nfcState READ nfcState NOTIFY nfcStateChanged)
	Q_PROPERTY(bool watchNfc READ watchNfc WRITE setWatchNfc NOTIFY watchNfcChanged)
	Q_PROPERTY(QString versionText READ versionText CONSTANT)
	Q_PROPERTY(QString deviceName READ deviceName NOTIFY deviceNameChanged)
	// true (the default): screenshots and screen recordings of the app come
	// out black, and the recent-apps list shows a blank card.
	Q_PROPERTY(bool blockScreenshots READ blockScreenshots WRITE setBlockScreenshots NOTIFY blockScreenshotsChanged)
public:
	enum NfcState {
		NfcReady = 0,   // NFC is on, or a YubiKey is plugged in over USB
		NfcMissing = 1, // the phone has no NFC
		NfcOff = 2      // NFC is switched off in the phone's settings
	};
	Q_ENUM(NfcState)

	explicit PhoneUi(QObject *parent = nullptr);

	QString themeMode() const { return m_themeMode; }
	void setThemeMode(const QString &mode);
	QString accent() const { return m_accent; }
	void setAccent(const QString &accent);
	bool light() const;
	QStringList accentChoices() const;
	QStringList accentNames() const;
	int nfcState() const { return m_nfcState; }
	bool watchNfc() const { return m_watchNfc; }
	void setWatchNfc(bool watch);
	QString versionText() const;
	QString deviceName() const { return m_deviceName; }
	void setDeviceName(const QString &name);
	bool blockScreenshots() const { return m_blockScreenshots; }
	void setBlockScreenshots(bool block);

	// For the screen tests: pretend the phone is in this state.
	void setTestState(int nfcState, bool systemDark);

	// Opens Android's NFC settings (a small panel on Android 10 and later).
	Q_INVOKABLE void openNfcSettings();
	// Looks at the phone's dark mode and NFC again. Called when the app
	// comes back to the front.
	Q_INVOKABLE void refresh();

signals:
	void lookChanged();
	void nfcStateChanged();
	void watchNfcChanged();
	void deviceNameChanged();
	void blockScreenshotsChanged();

private slots:
	void poll();

private:
	void applySystemBars();
	void applyScreenshotBlock();

	QString m_themeMode;
	QString m_accent;
	bool m_systemDark;
	int m_nfcState;
	bool m_watchNfc;
	bool m_testing;
	bool m_blockScreenshots;
	QString m_deviceName;
	QTimer m_poll;
};

#endif // PHONEUI_H

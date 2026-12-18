#ifndef SETTINGSPAGE_H
#define SETTINGSPAGE_H

#include <QDialog>
#include <QList>
#include <QPointer>
#include <QWidget>

class KeyboardLayoutTester;
class MainWindow;
class QAbstractButton;
class QLabel;
class QLineEdit;
class QScrollArea;
class QSpinBox;
class ThemeButton;

namespace PageUi {
class Segmented;
class ToggleSwitch;
}

//
// Settings: the look of the app, locking, automatic backups, the keyboard
// layout and how the app runs. Opened from the sidebar. Every change is
// saved right away; there is no Save button.
//
class SettingsPage : public QWidget
{
	Q_OBJECT
public:
	explicit SettingsPage(MainWindow *mainWindow, QWidget *parent = nullptr);
	// Reads the settings again.
	void refresh();
	// Scrolls to Automatic backups (from "Change backup settings").
	void showBackups();
	// "Brass", "Tangerine", ... for the accent colors, in the order of
	// Theme::accentChoices().
	static QStringList accentNames();
	// In its own window, while the Signet is locked or on the first
	// start: the header doesn't link to Device and backups, which is
	// only there once the Signet is unlocked.
	void setStandalone(bool standalone);
signals:
	void deviceRequested();
	void listSpacingChanged(bool compact);
protected:
	void paintEvent(QPaintEvent *event) override;
	void showEvent(QShowEvent *event) override;
private slots:
	void pickTheme(int index);
	void pickAccent(int index);
	void spacingChanged(int index);
	void lookChanged();
	void importIconPack();
	void removeIconPack();
	void showLockMenu();
	void localToggled(bool on);
	void removableToggled(bool on);
	void changeLocalFolder();
	void localDaysChanged(int days);
	void removableDaysChanged(int days);
	void removableFieldsEdited();
	void setUpKeyboard();
	void applyKeyboardLayout();
	void keyboardTesterClosing(bool applyChanges);
	void trayToggled(bool on);
	void portableToggled(bool on);
private:
	void save();
	void updateHeaderText();
	void updateIconPackText();
	void restyleFields();
	MainWindow *m_mainWindow;
	bool m_standalone;
	QScrollArea *m_scroll;
	QLabel *m_headerText;

	PageUi::Segmented *m_theme;
	QLabel *m_accentText;
	QList<QAbstractButton *> m_swatches;
	PageUi::Segmented *m_spacing;
	QLabel *m_iconPackText;
	ThemeButton *m_builtInIcons;

	ThemeButton *m_lockChoice;

	QWidget *m_backupsPanel;
	PageUi::ToggleSwitch *m_localSwitch;
	QWidget *m_localBox;
	QLabel *m_localFolder;
	QSpinBox *m_localDays;
	PageUi::ToggleSwitch *m_removableSwitch;
	QWidget *m_removableBox;
	QLineEdit *m_driveName;
	QLineEdit *m_driveFolder;
	QSpinBox *m_removableDays;
	QList<QWidget *> m_fields;

	QLabel *m_keyboardTitle;
	QLabel *m_keyboardText;
	ThemeButton *m_keyboardButton;
	QPointer<KeyboardLayoutTester> m_keyboardTester;

	PageUi::ToggleSwitch *m_tray;
	PageUi::ToggleSwitch *m_portable;
	QLabel *m_portableText;
};

//
// The Settings page in a window of its own, with Done at the bottom.
// For the first start of the app on a computer and while the Signet is
// locked; once it's unlocked, Settings is a page in the main window.
//
class SettingsWindow : public QDialog
{
	Q_OBJECT
public:
	explicit SettingsWindow(MainWindow *mainWindow, bool firstRun = false);
	SettingsPage *page() const
	{
		return m_page;
	}
protected:
	void paintEvent(QPaintEvent *event) override;
private:
	SettingsPage *m_page;
};

#endif // SETTINGSPAGE_H

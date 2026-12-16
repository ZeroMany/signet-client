#include "settingsdialog.h"
#include "mainwindow.h"
#include "keyboardlayouttester.h"

#include <QCheckBox>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>

#include <QPushButton>
#include <QLineEdit>
#include <QSpinBox>
#include <QFileDialog>
#include <QDir>
#include <QMessageBox>
#include <QStandardPaths>
#include <QResizeEvent>
#include <QShowEvent>

#include "entryiconprovider.h"
#include "appdirs.h"
#include "hardwarekeydialog.h"
#include "hwkey/loginkey.h"
#include "signetapplication.h"

#include "style.h"

SettingsDialog::SettingsDialog(MainWindow *mainWindow, bool initial) :
	QDialog(mainWindow),
	m_initial(initial),
	m_portable(nullptr),
	m_mainWindow(mainWindow)
{
	m_settings = mainWindow->getSettings();
	setWindowTitle("System settings");

	QPushButton *okayButton = new QPushButton("&Save");
	connect(okayButton, SIGNAL(pressed()), this, SLOT(okayPressed()));

	QPushButton *cancelButton = new QPushButton("Cancel");
	connect(cancelButton, SIGNAL(pressed()), this, SLOT(cancelPressed()));

	m_activeKeyboardLayout = m_settings->activeKeyboardLayout;
	m_keyboardLayouts = m_settings->keyboardLayouts;

	m_localBackups = new QCheckBox("Enable &local backups");
	m_localBackups->setChecked(m_settings->localBackups);

	m_localBackupPath = new QLineEdit(m_settings->localBackupPath);
	m_localBackupPath->setMinimumWidth(300);

	m_localBackupInterval = new QSpinBox();
	m_localBackupInterval->setSuffix(" days");
	m_localBackupInterval->setMinimum(1);
	m_localBackupInterval->setMaximum(60);
	m_localBackupInterval->setValue(m_settings->localBackupInterval);

	m_removableBackups = new QCheckBox("Enable &removable backups");
	m_removableBackups->setChecked(m_settings->removableBackups);

	m_removableBackupVolume = new QLineEdit(m_settings->removableBackupVolume);
	m_removableBackupDirectory = new QLineEdit(m_settings->removableBackupPath);

	m_removableBackupInterval = new QSpinBox();
	m_removableBackupInterval->setSuffix(" days");
	m_removableBackupInterval->setMinimum(1);
	m_removableBackupInterval->setMaximum(60);
	m_removableBackupInterval->setValue(m_settings->removableBackupInterval);

	QPushButton *localBackupPathBrowseButton = new QPushButton("Browse");
	connect(localBackupPathBrowseButton, SIGNAL(pressed()), this, SLOT(localBackupPathBrowse()));

	QLayout *buttonLayout = new QHBoxLayout();
	buttonLayout->setAlignment(Qt::AlignRight);
	buttonLayout->addWidget(okayButton);
	buttonLayout->addWidget(cancelButton);

	QHBoxLayout *localBackupPathLayout = new QHBoxLayout();
	localBackupPathLayout->addWidget(new genericText("Local backup path"));
	localBackupPathLayout->addWidget(m_localBackupPath);
	localBackupPathLayout->addWidget(localBackupPathBrowseButton);

	QHBoxLayout *localBackupIntervalLayout = new QHBoxLayout();
	localBackupIntervalLayout->addWidget(new genericText("Local backup every"));
	localBackupIntervalLayout->addWidget(m_localBackupInterval);

	QHBoxLayout *removableBackupVolumeLayout = new QHBoxLayout();
	removableBackupVolumeLayout->addWidget(new genericText("Removeable backup volume label"));
	removableBackupVolumeLayout->addWidget(m_removableBackupVolume);

	QHBoxLayout *removableBackupDirectoryLayout = new QHBoxLayout();
	removableBackupDirectoryLayout->addWidget(new genericText("Removeable backup directory name"));
	removableBackupDirectoryLayout->addWidget(m_removableBackupDirectory);

	QHBoxLayout *removableBackupIntervalLayout = new QHBoxLayout();
	removableBackupIntervalLayout->addWidget(new genericText("Removable backup every"));
	removableBackupIntervalLayout->addWidget(m_removableBackupInterval);

	bool keyboardLayoutConfigured = !m_settings->keyboardLayouts.isEmpty();
	QHBoxLayout *keyboardLayoutConfigurationLayout = new QHBoxLayout();
	if (keyboardLayoutConfigured) {
		keyboardLayoutConfigurationLayout->addWidget(new genericText("Keyboard layout"));
		m_configureKeyboardLayout = new QPushButton("Re&configure");
	} else {
		keyboardLayoutConfigurationLayout->addWidget(new genericText("Keyboard layout"));
		m_configureKeyboardLayout = new QPushButton("&Configure");
	}
	keyboardLayoutConfigurationLayout->addWidget(m_configureKeyboardLayout);
	connect(m_configureKeyboardLayout, SIGNAL(pressed()),
		this, SLOT(configureKeyboardLayout()));

	m_keyboardLayoutUnconfiguredWarning = new emphasisText(
        "Note: Signet's keyboard layout is not configured. Signet will default to a English(US) keyboard layout which will cause incorrect keys to be generated if this system uses a different layout.");
	m_keyboardLayoutUnconfiguredWarning->setWordWrap(true);
	if (keyboardLayoutConfigured) {
		m_keyboardLayoutUnconfiguredWarning->hide();
	}

	// Icon pack used for the small pictures next to each entry
	m_iconPackLabel = new genericText(QString());
	m_iconPackLabel->setWordWrap(true);
	QPushButton *importIconPackButton = new QPushButton("&Import icon pack...");
	connect(importIconPackButton, SIGNAL(pressed()), this, SLOT(importIconPack()));
	m_removeIconPackButton = new QPushButton("Use &built-in icons");
	connect(m_removeIconPackButton, SIGNAL(pressed()), this, SLOT(removeIconPack()));
	QHBoxLayout *iconPackLayout = new QHBoxLayout();
	iconPackLayout->addWidget(m_iconPackLabel, 1);
	iconPackLayout->addWidget(importIconPackButton);
	iconPackLayout->addWidget(m_removeIconPackButton);
	updateIconPackInfo();

	m_autoLockMinutes = new QSpinBox();
	m_autoLockMinutes->setRange(0, 240);
	m_autoLockMinutes->setSuffix(" minutes");
	m_autoLockMinutes->setSpecialValueText("Never");
	m_autoLockMinutes->setValue(m_settings->autoLockMinutes);
	QHBoxLayout *autoLockLayout = new QHBoxLayout();
	autoLockLayout->addWidget(new genericText("Log out after not using the app for"));
	autoLockLayout->addWidget(m_autoLockMinutes);

	// Refreshing the YubiKey challenge (only shown when a YubiKey is on)
	HwKey::ScryptParams hwScrypt;
	HwKey::Config hwCfg;
	bool hwKeyOn = HwKey::parseHashfn(SignetApplication::get()->getHashfn(), hwScrypt, hwCfg) &&
		       hwCfg.required;
	m_challengeRefreshDays = new QSpinBox();
	m_challengeRefreshDays->setRange(0, 365);
	m_challengeRefreshDays->setSuffix(" days");
	m_challengeRefreshDays->setSpecialValueText("Never");
	m_challengeRefreshDays->setValue(m_settings->challengeRefreshDays);
	QPushButton *refreshNowButton = new QPushButton("Refresh &now...");
	connect(refreshNowButton, SIGNAL(pressed()), this, SLOT(refreshChallengeNow()));
	QLabel *challengeRefreshLabel = new genericText("Refresh the YubiKey challenge every");
	QHBoxLayout *challengeRefreshLayout = new QHBoxLayout();
	challengeRefreshLayout->addWidget(challengeRefreshLabel);
	challengeRefreshLayout->addWidget(m_challengeRefreshDays);
	challengeRefreshLayout->addWidget(refreshNowButton);
	m_lastChallengeRefresh = new noteText(QString());
	m_lastChallengeRefresh->setWordWrap(true);
	updateLastChallengeRefresh();
	// The row goes straight into the dialog's layout, not into a widget of
	// its own: a wrapped label inside a nested widget doesn't get the
	// height it needs, which cropped the note's last line.
	challengeRefreshLabel->setVisible(hwKeyOn);
	m_challengeRefreshDays->setVisible(hwKeyOn);
	refreshNowButton->setVisible(hwKeyOn);
	m_lastChallengeRefresh->setVisible(hwKeyOn);

#ifndef Q_OS_MACOS
	m_minimizeToTray = new QCheckBox("&Minimize window to system tray");
	m_minimizeToTray->setChecked(m_settings->minimizeToTray);
#else
	m_minimizeToTray = nullptr;
#endif

	// Hidden where it can't work (see AppDirs::portableSupported)
	if (AppDirs::portableSupported()) {
		m_portable = new QCheckBox("&Portable: keep settings in the same folder as the Signet program");
		m_portable->setChecked(AppDirs::isPortable());
		m_portable->setToolTip("Settings are now kept in " +
				       QDir::toNativeSeparators(AppDirs::configDir()));
	}

	QVBoxLayout *topLayout = new QVBoxLayout();
	topLayout->setAlignment(Qt::AlignTop);
	topLayout->addWidget(m_localBackups);
	topLayout->addLayout(localBackupPathLayout);
	topLayout->addLayout(localBackupIntervalLayout);
	topLayout->addWidget(m_removableBackups);
	topLayout->addLayout(removableBackupVolumeLayout);
	topLayout->addLayout(removableBackupDirectoryLayout);
	topLayout->addLayout(removableBackupIntervalLayout);
	topLayout->addWidget(m_keyboardLayoutUnconfiguredWarning);
	topLayout->addLayout(keyboardLayoutConfigurationLayout);
	topLayout->addLayout(iconPackLayout);
	topLayout->addLayout(autoLockLayout);
	topLayout->addLayout(challengeRefreshLayout);
	topLayout->addWidget(m_lastChallengeRefresh);
#ifndef Q_OS_MACOS
	topLayout->addWidget(m_minimizeToTray);
#endif
	if (m_portable) {
		topLayout->addWidget(m_portable);
	}
	topLayout->addLayout(buttonLayout);
	setLayout(topLayout);
	setEnableDisable();
	connect(m_localBackups, SIGNAL(clicked(bool)), this, SLOT(setEnableDisable()));
	connect(m_removableBackups, SIGNAL(clicked(bool)), this, SLOT(setEnableDisable()));
}

// Qt sets a window's minimum height from its layout without counting the
// extra lines that wrapped text needs, so a narrow dialog crops it. Make
// the minimum height fit the wrapped text at the current width.
void SettingsDialog::fitHeightToText()
{
	QLayout *l = layout();
	if (!l || !l->hasHeightForWidth()) {
		return;
	}
	int h = l->totalHeightForWidth(width());
	if (h > 0 && h != minimumHeight()) {
		setMinimumHeight(h);
	}
}

void SettingsDialog::resizeEvent(QResizeEvent *event)
{
	QDialog::resizeEvent(event);
	fitHeightToText();
}

void SettingsDialog::showEvent(QShowEvent *event)
{
	QDialog::showEvent(event);
	fitHeightToText();
}

void SettingsDialog::updateLastChallengeRefresh()
{
	const QDateTime &last = m_settings->lastChallengeRefresh;
	m_lastChallengeRefresh->setText(last.isValid() ?
		QString("Last refreshed from this computer: %1. When it's due, you're asked right after "
			"unlocking: touch your YubiKey once, then hold the Signet's button.")
			.arg(QLocale().toString(last.date(), QLocale::LongFormat)) :
		QString("When it's due, you're asked right after unlocking: touch your YubiKey once, "
			"then hold the Signet's button."));
}

void SettingsDialog::refreshChallengeNow()
{
	HardwareKeyDialog *d = new HardwareKeyDialog(this, true);
	connect(d, SIGNAL(abort()), m_mainWindow, SLOT(abort()));
	connect(d, SIGNAL(saltChanged()), m_mainWindow, SLOT(noteChallengeRefreshed()));
	connect(d, SIGNAL(saltChanged()), this, SLOT(challengeRefreshed()));
	connect(d, SIGNAL(finished(int)), d, SLOT(deleteLater()));
	d->show();
}

void SettingsDialog::challengeRefreshed()
{
	updateLastChallengeRefresh();
	fitHeightToText();
}

void SettingsDialog::configureKeyboardLayout()
{
	QVector<struct signetdev_key> currentLayout;

	int n_keys;
	const signetdev_key *keymap = ::signetdev_get_keymap(&n_keys);
	for (int i = 0; i < n_keys; i++) {
		currentLayout.append(keymap[i]);
	}

	m_keyboardLayoutTester = new KeyboardLayoutTester(currentLayout, this);
	connect(m_keyboardLayoutTester, SIGNAL(closing(bool)),
		this, SLOT(keyboardLayoutTesterClosing(bool)));
	connect(m_keyboardLayoutTester, SIGNAL(applyChanges()),
		this, SLOT(applyKeyboardLayoutChanges()));
	m_keyboardLayoutTester->setWindowModality(Qt::WindowModal);
	m_keyboardLayoutTester->show();
}

void SettingsDialog::applyKeyboardLayoutChanges()
{
	auto keyboardLayout = m_keyboardLayoutTester->getLayout();
	::signetdev_set_keymap(keyboardLayout.data(), keyboardLayout.size());
	m_activeKeyboardLayout = QString("current");
	m_keyboardLayouts.insert("current", keyboardLayout);
	m_keyboardLayoutUnconfiguredWarning->hide();
	m_configureKeyboardLayout->setText("Reconfigure");
}

void SettingsDialog::keyboardLayoutTesterClosing(bool applyChanges)
{
	if (applyChanges) {
		applyKeyboardLayoutChanges();
	}
	m_keyboardLayoutTester->deleteLater();
}


void SettingsDialog::setEnableDisable()
{
	bool enableLocal = m_localBackups->isChecked();
	m_localBackupPath->setEnabled(enableLocal);
	m_localBackupInterval->setEnabled(enableLocal);

	bool enableRemovable = m_removableBackups->isChecked();
	m_removableBackupVolume->setEnabled(enableRemovable);
	m_removableBackupDirectory->setEnabled(enableRemovable);
	m_removableBackupInterval->setEnabled(enableRemovable);
}

void SettingsDialog::okayPressed()
{
	m_settings->localBackups = m_localBackups->isChecked();
	m_settings->localBackupPath = m_localBackupPath->text();
	m_settings->localBackupInterval = m_localBackupInterval->value();
	m_settings->removableBackups = m_removableBackups->isChecked();
	m_settings->removableBackupPath = m_removableBackupDirectory->text();
	m_settings->removableBackupVolume = m_removableBackupVolume->text();
	m_settings->removableBackupInterval = m_removableBackupInterval->value();
	m_settings->activeKeyboardLayout = m_activeKeyboardLayout;
	m_settings->keyboardLayouts = m_keyboardLayouts;
	m_settings->autoLockMinutes = m_autoLockMinutes->value();
	m_settings->challengeRefreshDays = m_challengeRefreshDays->value();
#ifndef Q_OS_MACOS
	m_settings->minimizeToTray = m_minimizeToTray->isChecked();
#endif
	if (!applyPortableChange()) {
		// The other settings are saved; the dialog stays open so the
		// error can be read and the switch is back where it was.
		return;
	}
	done(0);
}

// Moves the settings files if the portable switch was changed. Returns
// false (after telling the user why) if they couldn't be moved.
bool SettingsDialog::applyPortableChange()
{
	if (!m_portable || m_portable->isChecked() == AppDirs::isPortable()) {
		return true;
	}
	bool portable = m_portable->isChecked();

	// Write the current settings first so there is a config.json to move.
	m_mainWindow->saveSettings();

	QString error;
	if (!AppDirs::setPortable(portable, &error)) {
		m_portable->setChecked(!portable);
		SignetApplication::messageBoxError(QMessageBox::Warning, "Portable mode", error, this);
		return false;
	}
	m_portable->setToolTip("Settings are now kept in " +
			       QDir::toNativeSeparators(AppDirs::configDir()));
	// The icon pack moved with the settings, so redraw icons from there.
	emit IconPackNotifier::get()->changed();

	// If backups still go to the default folder, offer the matching
	// default for the new mode. Existing backups are never moved.
	QString docsDefault = QDir::cleanPath(
		QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + "/SignetBackups");
	QString portableDefault = QDir::cleanPath(AppDirs::programDir() + "/SignetBackups");
	QString oldDefault = portable ? docsDefault : portableDefault;
	QString newDefault = portable ? portableDefault : docsDefault;
	if (QDir::cleanPath(m_settings->localBackupPath) == oldDefault) {
		QMessageBox::StandardButton answer = QMessageBox::question(this, "Portable mode",
			"Local backups are saved in " + QDir::toNativeSeparators(oldDefault) +
			". Save new backups in " + QDir::toNativeSeparators(newDefault) +
			" instead?\n\nBackups you already have stay where they are.",
			QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
		if (answer == QMessageBox::Yes) {
			m_settings->localBackupPath = newDefault;
		}
	}
	return true;
}

void SettingsDialog::cancelPressed()
{
	done(1);
}

void SettingsDialog::localBackupPathBrowse()
{
	QDir dir(m_localBackupPath->text());
	QFileDialog *fd = new QFileDialog(this, "Local backup directory");
	fd->setDirectory(dir);
	fd->setFileMode(QFileDialog::Directory);
	if (!fd->exec()) {
		fd->deleteLater();
		return;
	}
	QStringList sl = fd->selectedFiles();
	if (sl.empty()) {
		fd->deleteLater();
		return;
	}
	m_localBackupPath->setText(sl.first());
	fd->deleteLater();
}

void SettingsDialog::updateIconPackInfo()
{
	EntryIconProvider::PackInfo pack = EntryIconProvider::activePack();
	QString name = pack.name.isEmpty() ? QString("unnamed pack") : pack.name;
	QString text = QString("Entry icons: %1%2, %3 icons%4")
		.arg(name)
		.arg(pack.version ? QString(" version %1").arg(pack.version) : QString())
		.arg(pack.iconCount)
		.arg(pack.imported ? QString(" (imported)") : QString(" (built in)"));
	m_iconPackLabel->setText(text);
	m_removeIconPackButton->setVisible(pack.imported);
}

void SettingsDialog::importIconPack()
{
	QString file = QFileDialog::getOpenFileName(this, "Import icon pack",
				QStandardPaths::writableLocation(QStandardPaths::DownloadLocation),
				"Icon pack (*.zip)");
	if (file.isEmpty()) {
		return;
	}
	QString error;
	if (!EntryIconProvider::importPack(file, &error)) {
		SignetApplication::messageBoxError(QMessageBox::Warning, "Import icon pack",
			"This icon pack could not be imported. " + error, this);
		return;
	}
	updateIconPackInfo();
	SignetApplication::messageBoxError(QMessageBox::Information, "Import icon pack",
		"The icon pack was imported and is now used for your entries.", this);
}

void SettingsDialog::removeIconPack()
{
	QString error;
	if (!EntryIconProvider::removeImportedPack(&error)) {
		SignetApplication::messageBoxError(QMessageBox::Warning, "Remove icon pack", error, this);
		return;
	}
	updateIconPackInfo();
}

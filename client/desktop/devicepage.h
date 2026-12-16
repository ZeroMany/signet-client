#ifndef DEVICEPAGE_H
#define DEVICEPAGE_H

#include <QDateTime>
#include <QPointer>
#include <QString>
#include <QTimer>
#include <QWidget>

class ButtonWaitWidget;
class LinkButton;
class MainWindow;
class QLabel;
class QMenu;
class QScrollArea;
class QShortcut;
class QVBoxLayout;
class QVariantAnimation;
class ThemeButton;
class UnlockProgress;

//
// A card that says what the Signet is doing: "Hold the button on your
// Signet", then "Got it. You can let go now.", then "Backing up" with a
// bar. Device and backups shows it under Back up now, and the wipe
// confirmation shows it in red.
//
class ActivityCard : public QWidget
{
	Q_OBJECT
public:
	enum Tone {
		Accent,
		Danger
	};
	enum Phase {
		Waiting,  // the Signet's button glows: press or hold it
		Working,  // the press was taken (a green light)
		Done
	};
	explicit ActivityCard(Tone tone = Accent, QWidget *parent = nullptr);
	void setPhase(Phase phase);
	Phase phase() const
	{
		return m_phase;
	}
	Tone tone() const
	{
		return m_tone;
	}
	// 0 to 1, over and over while waiting.
	qreal pulse() const;
	void setTitle(const QString &title);
	void setText(const QString &text);
	UnlockProgress *bar() const
	{
		return m_bar;
	}
	void setBarVisible(bool visible);
	// The button on the right: Cancel while waiting, Close when done.
	void setButton(const QString &text, bool visible);
	// Shows the seconds left of a ButtonWaitWidget (which stays hidden),
	// and the button cancels it.
	void follow(ButtonWaitWidget *wait);
signals:
	void buttonClicked();
protected:
	void paintEvent(QPaintEvent *event) override;
	void showEvent(QShowEvent *event) override;
	void hideEvent(QHideEvent *event) override;
private:
	Tone m_tone;
	Phase m_phase;
	QWidget *m_tile;
	QLabel *m_title;
	QLabel *m_text;
	QWidget *m_barBox;
	UnlockProgress *m_bar;
	class ActivityRing *m_ring;
	ThemeButton *m_button;
	QShortcut *m_esc;
	QVariantAnimation *m_pulse;
};

//
// Device and backups: backing up and restoring, how the Signet unlocks,
// importing and exporting, and erasing it. Opened from the sidebar.
//
class DevicePage : public QWidget
{
	Q_OBJECT
public:
	// The two things that show their progress on this page.
	enum Activity {
		Backup,
		Export
	};
	DevicePage(MainWindow *mainWindow, QWidget *parent = nullptr);
	// Reads the backups, the YubiKey and the settings again.
	void refresh();
	void setEntryCount(int count);
	// While a backup or an export runs, the rest of the page waits.
	void setBusy(bool busy);

	// A button press for a backup or an export, in a card on this page.
	// The returned widget stays hidden; the card follows it.
	ButtonWaitWidget *beginWait(Activity activity, const QString &action, bool longPress,
				    const QString &text);
	void endWait();
	// The press was taken: "Got it. You can let go now." for a moment,
	// then the title and text, with a bar the caller moves.
	UnlockProgress *startWork(Activity activity, const QString &title, const QString &text);
	// "Exported to ..." with a Close button.
	void showDone(Activity activity, const QString &title, const QString &text);
	// Hides the card.
	void finishWork();

	// "just now", "today", "yesterday", "3 days ago"
	static QString agoText(const QDateTime &when);
	// "Sunday 13 December 2026"
	static QString dateText(const QDateTime &when);
	// "Documents > SignetBackups", or the folder's own path.
	static QString folderText(const QString &path);
signals:
	void backupNow();
	void backupElsewhere();
	void restore();
	void backupSettings();
	void changePassword();
	void manageYubiKey();
	void refreshChallenge();
	void challengeDaysChanged(int days);
	void importKeePass();
	void importPass();
	void importCSV();
	void exportCSV();
	void passwordSlots();
	void resetRequested();
	void wipeRequested();
	// A backup or an export started or ended: the sidebar waits too.
	void busyChanged(bool busy);
protected:
	void paintEvent(QPaintEvent *event) override;
private slots:
	void showImportMenu();
	void showRefreshMenu();
	void cardButtonClicked();
	void showLaterText();
private:
	MainWindow *m_mainWindow;
	QScrollArea *m_scroll;
	int m_entryCount;
	bool m_busy;

	QLabel *m_subtitle;

	QWidget *m_backupState;    // the green check (or the orange warning)
	QLabel *m_backupTitle;
	QLabel *m_backupText;
	ThemeButton *m_backupButton;
	ThemeButton *m_restoreButton;
	QLabel *m_localState;
	QLabel *m_localText;
	QLabel *m_removableTitle;
	QLabel *m_removableState;
	QLabel *m_removableText;
	LinkButton *m_settingsLink;
	LinkButton *m_elsewhereLink;

	QLabel *m_yubiKeyBadge;
	QLabel *m_yubiKeyText;
	ThemeButton *m_yubiKeyButton;
	QWidget *m_refreshRow;
	QLabel *m_refreshText;
	ThemeButton *m_refreshChoice;
	QWidget *m_recoveryRow;
	QWidget *m_yubiKeyRow;

	ThemeButton *m_importButton;
	QMenu *m_importMenu;
	QAction *m_importPassAction;
	ThemeButton *m_exportButton;
	QWidget *m_slotsRow;
	QWidget *m_exportRow;
	QWidget *m_exportCardBox;

	QList<QWidget *> m_actionButtons;

	ActivityCard *m_backupCard;
	ActivityCard *m_exportCard;
	ActivityCard *m_activeCard;
	QPointer<ButtonWaitWidget> m_wait;
	QString m_laterTitle;
	QString m_laterText;
	QTimer m_laterTimer;
	ActivityCard *card(Activity activity) const;
};

#endif // DEVICEPAGE_H

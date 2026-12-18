#ifndef DEVICECONFIRM_H
#define DEVICECONFIRM_H

#include <QDateTime>
#include <QPointer>
#include <QString>
#include <QWidget>

class ActivityCard;
class ButtonWaitWidget;
class LinkButton;
class QLabel;
class ThemeButton;
class UnlockField;
class TickBox;

//
// "Wipe this Signet?" (or Reset, or Restore a backup) over the dimmed
// window: a tick box and, to wipe or reset, typing WIPE or RESET before
// the red button works. Then "Hold the button on your Signet to wipe it"
// in the same card.
//
// It sits on top of the main window, which keeps it while the Signet
// locks itself for the wipe.
//
class DeviceConfirm : public QWidget
{
	Q_OBJECT
public:
	enum Kind {
		Wipe,
		Reset,
		Restore
	};
	DeviceConfirm(Kind kind, QWidget *window);
	Kind kind() const
	{
		return m_kind;
	}
	// How many entries the Signet holds; -1 while it is locked.
	void setEntryCount(int count);
	// "Your last backup was 3 days ago.", with "Back up first" if it can.
	void setLastBackup(const QDateTime &when, bool canBackUp);
	// The backup to restore: its name, when it was saved and, for a
	// sealed backup, a sentence on how it was opened.
	void setRestoreFile(const QString &name, const QDateTime &saved,
			    const QString &sealNote = QString());
	// "Locking your Signet first", while it locks.
	void showLocking();
	// The press, in the card. The returned widget stays hidden.
	ButtonWaitWidget *beginWait(const QString &action, bool longPress);
	void endWait();
signals:
	void confirmed();
	void backupFirst();
	// Keep my data, or Esc before anything started.
	void closeRequested();
protected:
	void paintEvent(QPaintEvent *event) override;
	void keyPressEvent(QKeyEvent *event) override;
	void mousePressEvent(QMouseEvent *event) override;
	bool eventFilter(QObject *watched, QEvent *event) override;
	void showEvent(QShowEvent *event) override;
private slots:
	void updateGo();
	void go();
	void cancelWait();
private:
	void placeCard();
	void updateTexts();
	QString word() const;
	Kind m_kind;
	int m_entryCount;
	QString m_restoreName;
	QDateTime m_restoreSaved;
	QString m_restoreSealNote;

	QWidget *m_card;
	QLabel *m_heading;
	QWidget *m_ask;
	QLabel *m_desc;
	QLabel *m_backupLabel;
	LinkButton *m_backupLink;
	TickBox *m_tick;
	QWidget *m_wordBox;
	UnlockField *m_word;
	ThemeButton *m_keep;
	ThemeButton *m_go;

	QWidget *m_hold;
	ActivityCard *m_holdCard;
	ThemeButton *m_cancel;
	QPointer<ButtonWaitWidget> m_wait;
};

#endif // DEVICECONFIRM_H

#ifndef UNLOCKPAGE_H
#define UNLOCKPAGE_H

#include <QAbstractButton>
#include <QProgressBar>
#include <QStringList>
#include <QWidget>

class QLabel;
class QLineEdit;
class QVBoxLayout;
class QVariantAnimation;
class ButtonWaitWidget;
class ThemeButton;

//
// The pages shown while the Signet is locked, not plugged in or busy: a
// card in the middle of the window with the Signet mark above it and a
// note below it, as in the design's Unlock screen.
//

// A drawing of the Signet (or the YubiKey) that shows what to do.
class UnlockArt : public QWidget
{
	Q_OBJECT
public:
	enum Kind {
		NoDevice,       // a dashed Signet, an arrow and a computer
		Signet,         // the Signet, light on
		SignetWaiting,  // the Signet with its button glowing
		SignetAlert,    // the Signet with a red light
		YubiKeyWaiting  // the YubiKey with its button glowing
	};
	explicit UnlockArt(Kind kind = Signet, QWidget *parent = nullptr);
	void setKind(Kind kind);
	Kind kind() const
	{
		return m_kind;
	}
	QSize sizeHint() const override;
protected:
	void paintEvent(QPaintEvent *event) override;
	void showEvent(QShowEvent *event) override;
	void hideEvent(QHideEvent *event) override;
private:
	void updatePulse();
	Kind m_kind;
	QVariantAnimation *m_pulse;
};

// The steps of unlocking (Password, YubiKey, Signet button). The steps
// before the current one have a check mark.
class UnlockSteps : public QWidget
{
	Q_OBJECT
public:
	explicit UnlockSteps(QWidget *parent = nullptr);
	// current: the step being done now, from 0. labels.size() marks them
	// all done.
	void setSteps(const QStringList &labels, int current);
	QSize sizeHint() const override;
	QSize minimumSizeHint() const override;
protected:
	void paintEvent(QPaintEvent *event) override;
private:
	QStringList m_labels;
	int m_current;
};

// The seconds left, in a ring that empties, with "seconds left before it
// stops waiting" next to it.
class UnlockCountdown : public QWidget
{
	Q_OBJECT
public:
	explicit UnlockCountdown(QWidget *parent = nullptr);
	void setTotal(int seconds);
	void setLeft(int seconds);
	QSize sizeHint() const override;
protected:
	void paintEvent(QPaintEvent *event) override;
private:
	int m_total;
	int m_left;
};

// A thin rounded bar in the accent color.
class UnlockProgress : public QProgressBar
{
	Q_OBJECT
public:
	explicit UnlockProgress(QWidget *parent = nullptr);
	QSize sizeHint() const override;
	QSize minimumSizeHint() const override;
protected:
	void paintEvent(QPaintEvent *event) override;
};

// A text box in the new look: rounded, with a colored border while it
// has the focus, and for a password a button that shows what was typed.
class UnlockField : public QWidget
{
	Q_OBJECT
public:
	enum Kind { Password, Code };
	explicit UnlockField(Kind kind, QWidget *parent = nullptr);
	QLineEdit *edit() const
	{
		return m_edit;
	}
	void setError(bool error);
	QSize sizeHint() const override;
protected:
	bool eventFilter(QObject *watched, QEvent *event) override;
	void paintEvent(QPaintEvent *event) override;
	void mousePressEvent(QMouseEvent *event) override;
private slots:
	void toggleShow();
private:
	QLineEdit *m_edit;
	ThemeButton *m_showButton;
	bool m_error;
};

// Text in the accent color that works like a button.
class LinkButton : public QAbstractButton
{
	Q_OBJECT
public:
	explicit LinkButton(const QString &text, QWidget *parent = nullptr);
	// Gray instead of the accent color.
	void setSoft(bool soft)
	{
		m_soft = soft;
		update();
	}
	QSize sizeHint() const override;
protected:
	void paintEvent(QPaintEvent *event) override;
	void enterEvent(QEnterEvent *event) override;
	void leaveEvent(QEvent *event) override;
private:
	bool m_hover;
	bool m_soft;
};

// "Press the button on your Signet" (or "Touch your YubiKey") with the
// seconds left and Cancel (Esc).
class UnlockWaitPanel : public QWidget
{
	Q_OBJECT
public:
	explicit UnlockWaitPanel(QWidget *parent = nullptr);
	void setText(const QString &title, const QString &text);
	void setTotal(int seconds);
	void setLeft(int seconds);
	// Follows a ButtonWaitWidget (which stays hidden): its seconds left,
	// and Cancel cancels it.
	void follow(ButtonWaitWidget *wait);
signals:
	void cancelRequested();
private:
	QLabel *m_title;
	QLabel *m_text;
	UnlockCountdown *m_countdown;
};

class UnlockPage : public QWidget
{
	Q_OBJECT
public:
	explicit UnlockPage(QWidget *parent = nullptr);
	// The inside of the card, top to bottom, 22 design pixels apart.
	QVBoxLayout *body() const
	{
		return m_body;
	}
	void setFooter(const QString &text);
	// "Signet works fully offline. ... it locks itself after 10 minutes
	// without use." 0 minutes: it doesn't lock by itself.
	static QString footerText(int autoLockMinutes);
	static void setFooterMinutes(int autoLockMinutes);
	// A few buttons in the top right corner, over the page: Settings,
	// the Signet's menu and About while it's locked. The page owns it.
	void setCorner(QWidget *corner);

	// Text in the card, in the design's sizes.
	static QLabel *titleLabel(const QString &text, Qt::Alignment align = Qt::AlignHCenter);
	static QLabel *textLabel(const QString &text, Qt::Alignment align = Qt::AlignHCenter);
	static QLabel *smallLabel(const QString &text, Qt::Alignment align = Qt::AlignHCenter);
protected:
	void paintEvent(QPaintEvent *event) override;
	void resizeEvent(QResizeEvent *event) override;
private:
	void placeCorner();
	QVBoxLayout *m_body;
	QLabel *m_footer;
	QWidget *m_corner;
};

// A page with a drawing, a title, a line of text and, if wanted, a
// progress bar or buttons: "Plug in your Signet", "Opening your vault",
// "Wiping your Signet" and so on.
class UnlockStatusPage : public UnlockPage
{
	Q_OBJECT
public:
	UnlockStatusPage(UnlockArt::Kind art, const QString &title, const QString &text,
			 QWidget *parent = nullptr);
	void setArt(UnlockArt::Kind art);
	void setTitle(const QString &title);
	void setText(const QString &text);
	void setNote(const QString &note);
	// Shows the unlocking steps above the drawing.
	void setSteps(const QStringList &labels, int current);
	// A bar under the text; LoggedInWidget and the wipe, backup and
	// restore code move it.
	UnlockProgress *addProgress();
	ThemeButton *addButton(const QString &text, bool primary);
	// A link under everything else, like "Opening your accounts...".
	LinkButton *addLink(const QString &text);
private:
	UnlockSteps *m_steps;
	UnlockArt *m_art;
	QLabel *m_title;
	QLabel *m_text;
	QLabel *m_note;
	QWidget *m_extra;
	QVBoxLayout *m_extraLayout;
};

// The page for a button press while the Signet is locked (wiping it,
// changing the master password and so on).
class ButtonWaitPage : public UnlockPage
{
	Q_OBJECT
public:
	ButtonWaitPage(const QString &action, bool longPress, QWidget *parent = nullptr);
	ButtonWaitWidget *wait() const
	{
		return m_wait;
	}
private:
	ButtonWaitWidget *m_wait;
};

#endif // UNLOCKPAGE_H

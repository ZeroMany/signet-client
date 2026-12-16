#ifndef BUTTONWAITWIDGET_H
#define BUTTONWAITWIDGET_H

#include <QWidget>
#include <QString>

class ThemeButton;
class QVariantAnimation;

//
// The card that asks you to press (or hold) the button on your Signet,
// with the seconds left and a Cancel button (Esc).
//
class ButtonWaitWidget : public QWidget
{
	Q_OBJECT
	ThemeButton *m_cancelButton;
	QVariantAnimation *m_pulse;
	int m_timeLeft;
	QString m_action;
	bool m_longPress;
	bool m_timeoutOccured;
	//TODO: We need to do away with this
	// constant. The device should decide
	// the timeout
	const static int sTimeoutPeriod = 10;
protected:
	void paintEvent(QPaintEvent *event) override;
	void resizeEvent(QResizeEvent *event) override;
	void showEvent(QShowEvent *event) override;
	void hideEvent(QHideEvent *event) override;
public:
	// action says what the press is for, like "copy the GitHub password".
	ButtonWaitWidget(QString action, bool longPress = false, QWidget *parent = nullptr);
	void resetTimeout();
	int timeLeft() const
	{
		return m_timeLeft;
	}
	QSize sizeHint() const override;
	QSize minimumSizeHint() const override;
	// "Press the button on your Signet" (or "Hold ...").
	QString title() const;
	// "to unlock your Signet", and for a long press how long to hold.
	QString detail() const;
	// What the press is for, without "to": "unlock your Signet".
	QString action() const
	{
		return m_action;
	}
	bool longPress() const
	{
		return m_longPress;
	}
public slots:
	void signetdevTimerEvent(int);
	// Same as pressing Cancel.
	void cancel();
signals:
	void timeout();
	void canceled();
	void timeLeftChanged(int seconds);
};

#endif // BUTTONWAITWIDGET_H

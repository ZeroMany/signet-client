#ifndef TOUCHPROMPT_H
#define TOUCHPROMPT_H

#include <QDialog>
#include <QPointer>
#include <QTimer>
#include <functional>
#include "hwkey/loginkeybuilder.h"

class UnlockWaitPanel;

// "Touch your YubiKey" with the seconds left and Cancel, in the look of
// the unlock window. Shown while a LoginKeyBuilder waits for the
// YubiKey. Pressing Cancel cancels the builder. The prompt closes and
// deletes itself when the builder finishes.
class TouchPrompt : public QDialog
{
	Q_OBJECT
public:
	TouchPrompt(HwKey::LoginKeyBuilder *builder, int slot, const QString &title,
		    const QString &extra, QWidget *parent);
	// Shows a prompt each time `builder` starts waiting for a touch.
	static void attach(HwKey::LoginKeyBuilder *builder, QWidget *parent, const QString &title,
			   const QString &extra = QString());
	// Same, but asks `extra` for the text each time (it can change per step).
	static void attach(HwKey::LoginKeyBuilder *builder, QWidget *parent, const QString &title,
			   std::function<QString()> extra);
protected:
	void paintEvent(QPaintEvent *event) override;
private slots:
	void userClosed(int result);
	void builderFinished(int status);
	void tick();
private:
	QPointer<HwKey::LoginKeyBuilder> m_builder;
	UnlockWaitPanel *m_panel;
	QTimer m_timer;
	int m_left;
	bool m_closing;
	void restart();
};

#endif

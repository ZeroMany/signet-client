#include "touchprompt.h"
#include "hwkey/loginkeybuilder.h"
#include "theme.h"
#include "unlockpage.h"

#include <QMessageBox>
#include <QPainter>
#include <QPointer>
#include <QVBoxLayout>

namespace {
// The YubiKey waits about this long for a touch (see yubikeyhid.h).
const int kTouchSeconds = 15;
}

TouchPrompt::TouchPrompt(HwKey::LoginKeyBuilder *builder, int slot, const QString &title,
			 const QString &extra, QWidget *parent) :
	QDialog(parent, Qt::Dialog | Qt::MSWindowsFixedSizeDialogHint | Qt::WindowTitleHint | Qt::WindowCloseButtonHint),
	m_builder(builder),
	m_left(kTouchSeconds),
	m_closing(false)
{
	setWindowModality(Qt::WindowModal);
	setWindowTitle(title);
	m_panel = new UnlockWaitPanel();
	QString text = QString("It\u2019s blinking now (slot %1). Touch it once.").arg(slot);
	if (!extra.isEmpty()) {
		text += " " + extra;
	}
	m_panel->setText("Touch your YubiKey", text);
	QVBoxLayout *l = new QVBoxLayout(this);
	int margin = Theme::px(28);
	l->setContentsMargins(margin, margin, margin, margin);
	l->addWidget(m_panel);
	setAccessibleName(title);
	setAccessibleDescription("Touch your YubiKey. " + text);
	setFixedWidth(Theme::px(480));

	connect(m_panel, SIGNAL(cancelRequested()), this, SLOT(reject()));
	connect(this, SIGNAL(finished(int)), this, SLOT(userClosed(int)));
	connect(builder, SIGNAL(finished(int)), this, SLOT(builderFinished(int)));
	connect(builder, &HwKey::LoginKeyBuilder::touchAgain, this, [this](int s) {
		m_panel->setText("Touch your YubiKey again",
				 QString("That answer came back too quickly to be a fresh touch. Maybe your "
					 "finger was already on the key. Lift it, and when the YubiKey blinks "
					 "again (slot %1), touch it once.").arg(s));
		restart();
	});
	// If the window that started this goes away, close the prompt too.
	connect(builder, &QObject::destroyed, this, [this]() { builderFinished(HwKey::STATUS_CANCELED); });
	m_timer.setInterval(1000);
	connect(&m_timer, SIGNAL(timeout()), this, SLOT(tick()));
	restart();
}

void TouchPrompt::restart()
{
	m_left = kTouchSeconds;
	m_panel->setTotal(kTouchSeconds);
	m_timer.start();
}

void TouchPrompt::tick()
{
	if (m_left > 0) {
		m_left--;
	}
	m_panel->setLeft(m_left);
}

void TouchPrompt::paintEvent(QPaintEvent *event)
{
	Q_UNUSED(event);
	QPainter p(this);
	p.fillRect(rect(), Theme::colors().panel);
}

void TouchPrompt::attach(HwKey::LoginKeyBuilder *builder, QWidget *parent, const QString &title,
			 const QString &extra)
{
	attach(builder, parent, title, [extra]() { return extra; });
}

void TouchPrompt::attach(HwKey::LoginKeyBuilder *builder, QWidget *parent, const QString &title,
			 std::function<QString()> extra)
{
	QPointer<QWidget> p(parent);
	QObject::connect(builder, &HwKey::LoginKeyBuilder::touchNeeded, parent,
			 [builder, p, title, extra](int slot) {
		if (!p) {
			return;
		}
		TouchPrompt *prompt = new TouchPrompt(builder, slot, title, extra(), p);
		prompt->show();
	});
}

void TouchPrompt::userClosed(int result)
{
	Q_UNUSED(result);
	if (m_closing) {
		return;
	}
	m_closing = true;
	// The user pressed Cancel or closed the window: stop waiting.
	if (m_builder) {
		disconnect(m_builder, nullptr, this, nullptr);
		m_builder->cancel();
	}
	deleteLater();
}

void TouchPrompt::builderFinished(int status)
{
	Q_UNUSED(status);
	if (m_closing) {
		return;
	}
	m_closing = true;
	if (m_builder) {
		disconnect(m_builder, nullptr, this, nullptr);
	}
	done(QMessageBox::Ok);
	deleteLater();
}

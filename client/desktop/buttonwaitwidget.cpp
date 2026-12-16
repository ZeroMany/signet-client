#include "buttonwaitwidget.h"
#include "signetapplication.h"
#include "theme.h"
#include "themebutton.h"

#include <QPainter>
#include <QPainterPath>
#include <QShortcut>
#include <QVariantAnimation>

ButtonWaitWidget::ButtonWaitWidget(QString action, bool longPress, QWidget *parent) :
	QWidget(parent),
	m_timeLeft(sTimeoutPeriod),
	m_longPress(longPress),
	m_timeoutOccured(false)
{
	// Callers say "to unlock" or just "unlock"; the card adds the "to".
	m_action = action.trimmed();
	if (m_action.startsWith("to ")) {
		m_action = m_action.mid(3);
	}

	setAttribute(Qt::WA_StyledBackground, false);
	setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);

	m_cancelButton = new ThemeButton("Cancel", ThemeButton::Outline, this);
	m_cancelButton->setHint("Esc");
	m_cancelButton->setToolTip("Stop waiting for the button (Esc)");
	m_cancelButton->resize(m_cancelButton->sizeHint());
	connect(m_cancelButton, SIGNAL(clicked()), this, SIGNAL(canceled()));

	QShortcut *esc = new QShortcut(QKeySequence(Qt::Key_Escape), this);
	esc->setContext(Qt::WindowShortcut);
	connect(esc, SIGNAL(activated()), this, SIGNAL(canceled()));

	m_pulse = new QVariantAnimation(this);
	m_pulse->setStartValue(0.0);
	m_pulse->setEndValue(1.0);
	m_pulse->setDuration(1400);
	m_pulse->setLoopCount(-1);
	connect(m_pulse, &QVariantAnimation::valueChanged, this, [this]() { update(); });

	SignetApplication *app = SignetApplication::get();
	connect(app, SIGNAL(signetdevTimerEvent(int)),
		this, SLOT(signetdevTimerEvent(int)));
}

QString ButtonWaitWidget::title() const
{
	return m_longPress ? "Hold the button on your Signet" : "Press the button on your Signet";
}

QString ButtonWaitWidget::detail() const
{
	QString text = "to " + m_action;
	if (m_longPress) {
		text += ". Keep holding it for about 2 seconds.";
	}
	return text;
}

QSize ButtonWaitWidget::sizeHint() const
{
	return QSize(Theme::px(640), Theme::px(82));
}

QSize ButtonWaitWidget::minimumSizeHint() const
{
	return QSize(Theme::px(360), Theme::px(82));
}

void ButtonWaitWidget::resizeEvent(QResizeEvent *event)
{
	QWidget::resizeEvent(event);
	QSize s = m_cancelButton->sizeHint();
	m_cancelButton->setGeometry(width() - Theme::px(16) - s.width(), (height() - s.height()) / 2, s.width(), s.height());
}

void ButtonWaitWidget::showEvent(QShowEvent *event)
{
	QWidget::showEvent(event);
	m_pulse->start();
}

void ButtonWaitWidget::hideEvent(QHideEvent *event)
{
	QWidget::hideEvent(event);
	m_pulse->stop();
}

void ButtonWaitWidget::paintEvent(QPaintEvent *event)
{
	Q_UNUSED(event);
	const Theme::Palette &c = Theme::colors();
	QColor accent = Theme::accent();
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
	p.setPen(QPen(Theme::mix(accent, c.card, 0.45), 1));
	p.setBrush(c.card);
	p.drawRoundedRect(r, Theme::px(16), Theme::px(16));

	// The Signet, with its button glowing.
	int tile = Theme::px(52);
	QRectF tileRect(Theme::px(16), (height() - tile) / 2.0, tile, tile);
	p.setPen(Qt::NoPen);
	p.setBrush(c.hover);
	p.drawRoundedRect(tileRect, Theme::px(14), Theme::px(14));
	qreal s = Theme::scale();
	QPointF o(tileRect.center().x() - 15 * s, tileRect.center().y() - 19 * s);
	p.setPen(QPen(c.textSoft, 1.6 * s));
	p.setBrush(Qt::NoBrush);
	p.drawRoundedRect(QRectF(o.x() + 10 * s, o.y() + 1 * s, 10 * s, 7 * s), 1.5 * s, 1.5 * s);
	p.setPen(Qt::NoPen);
	p.setBrush(c.buttonBorder);
	p.drawRoundedRect(QRectF(o.x() + 3 * s, o.y() + 8 * s, 24 * s, 29 * s), 6 * s, 6 * s);
	QPointF dot(o.x() + 15 * s, o.y() + 24 * s);
	qreal t = m_pulse->currentValue().toReal();
	QColor ring = accent;
	ring.setAlphaF(0.9 * (1 - t));
	p.setPen(QPen(ring, 2 * s));
	p.setBrush(Qt::NoBrush);
	p.drawEllipse(dot, 7 * s * (1 + 0.9 * t), 7 * s * (1 + 0.9 * t));
	p.setPen(Qt::NoPen);
	p.setBrush(accent);
	p.drawEllipse(dot, 4.6 * s, 4.6 * s);

	// The seconds left, in a ring that empties.
	int ringSize = Theme::px(36);
	int right = m_cancelButton->geometry().left() - Theme::px(12);
	QRectF ringRect(right - ringSize, (height() - ringSize) / 2.0, ringSize, ringSize);
	QRectF arcRect = ringRect.adjusted(Theme::px(3), Theme::px(3), -Theme::px(3), -Theme::px(3));
	p.setBrush(Qt::NoBrush);
	p.setPen(QPen(c.cardBorder, Theme::px(3)));
	p.drawEllipse(arcRect);
	QPen arcPen(accent, Theme::px(3));
	arcPen.setCapStyle(Qt::RoundCap);
	p.setPen(arcPen);
	qreal part = qBound(0.0, m_timeLeft / (qreal)sTimeoutPeriod, 1.0);
	p.drawArc(arcRect, 90 * 16, (int)(-360 * 16 * part));
	p.setPen(c.text);
	p.setFont(Theme::font(13, QFont::DemiBold));
	p.drawText(ringRect, Qt::AlignCenter, QString::number(qMax(0, m_timeLeft)));

	// The words.
	int textLeft = tileRect.right() + Theme::px(16);
	int textWidth = ringRect.left() - Theme::px(16) - textLeft;
	QFont titleFont = Theme::font(15, QFont::DemiBold);
	QFont detailFont = Theme::font(13);
	QFontMetrics tm(titleFont), dm(detailFont);
	int textHeight = tm.height() + Theme::px(3) + dm.height();
	int top = (height() - textHeight) / 2;
	p.setFont(titleFont);
	p.setPen(c.text);
	p.drawText(QRect(textLeft, top, textWidth, tm.height()), Qt::AlignLeft | Qt::AlignVCenter,
		   tm.elidedText(title(), Qt::ElideRight, textWidth));
	p.setFont(detailFont);
	p.setPen(c.textSoft);
	p.drawText(QRect(textLeft, top + tm.height() + Theme::px(3), textWidth, dm.height()), Qt::AlignLeft | Qt::AlignVCenter,
		   dm.elidedText(detail(), Qt::ElideRight, textWidth));
}

void ButtonWaitWidget::cancel()
{
	emit canceled();
}

void ButtonWaitWidget::resetTimeout()
{
	m_timeLeft = sTimeoutPeriod;
	update();
}

void ButtonWaitWidget::signetdevTimerEvent(int val)
{
	m_timeLeft = val;
	if (!m_timeLeft && !m_timeoutOccured) {
		m_timeoutOccured = true;
		timeout();
	}
	update();
	emit timeLeftChanged(m_timeLeft);
}

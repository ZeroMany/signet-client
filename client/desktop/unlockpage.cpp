#include "unlockpage.h"
#include "buttonwaitwidget.h"
#include "theme.h"
#include "themebutton.h"

#include <QEvent>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScrollArea>
#include <QShortcut>
#include <QVariantAnimation>
#include <QVBoxLayout>

namespace {

// Colors of the drawings, as in the design.
const QColor kOutline("#7C8591");
const QColor kBody("#2A3038");
const QColor kBodyEdge("#3A414B");
const QColor kButtonIdle("#4A525D");
const QColor kDashed("#5A626D");

int g_footerMinutes = 10;

QColor withAlpha(QColor c, qreal a)
{
	c.setAlphaF(qBound(0.0, a, 1.0));
	return c;
}

}

// ---- UnlockArt ----

UnlockArt::UnlockArt(Kind kind, QWidget *parent) :
	QWidget(parent),
	m_kind(kind)
{
	setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	setFixedHeight(Theme::px(128));
	m_pulse = new QVariantAnimation(this);
	m_pulse->setStartValue(0.0);
	m_pulse->setEndValue(1.0);
	m_pulse->setDuration(1400);
	m_pulse->setLoopCount(-1);
	connect(m_pulse, &QVariantAnimation::valueChanged, this, [this]() { update(); });
}

void UnlockArt::setKind(Kind kind)
{
	m_kind = kind;
	updatePulse();
	update();
}

QSize UnlockArt::sizeHint() const
{
	return QSize(Theme::px(396), Theme::px(128));
}

void UnlockArt::showEvent(QShowEvent *event)
{
	QWidget::showEvent(event);
	updatePulse();
}

void UnlockArt::hideEvent(QHideEvent *event)
{
	QWidget::hideEvent(event);
	m_pulse->stop();
}

void UnlockArt::updatePulse()
{
	bool waiting = m_kind == SignetWaiting || m_kind == YubiKeyWaiting;
	if (waiting && isVisible()) {
		if (m_pulse->state() != QAbstractAnimation::Running) {
			m_pulse->start();
		}
	} else {
		m_pulse->stop();
	}
}

void UnlockArt::paintEvent(QPaintEvent *event)
{
	Q_UNUSED(event);
	const Theme::Palette &c = Theme::colors();
	QColor accent = Theme::accent();
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	p.setPen(Qt::NoPen);
	p.setBrush(c.inset);
	p.drawRoundedRect(QRectF(rect()), Theme::px(16), Theme::px(16));

	qreal s = Theme::scale();
	qreal t = m_pulse->state() == QAbstractAnimation::Running ? m_pulse->currentValue().toReal() : 0;
	auto pulse = [&](QPointF centre, qreal radius, qreal width) {
		p.setBrush(Qt::NoBrush);
		p.setPen(QPen(withAlpha(accent, 0.9 * (1 - t)), width));
		qreal r = radius * (1 + 0.7 * t);
		p.drawEllipse(centre, r, r);
	};

	if (m_kind == YubiKeyWaiting) {
		// 150 x 64 in the design.
		QPointF o((width() - 150 * s) / 2, (height() - 64 * s) / 2);
		auto at = [&](qreal x, qreal y) { return QPointF(o.x() + x * s, o.y() + y * s); };
		p.setBrush(Qt::NoBrush);
		p.setPen(QPen(kOutline, 2 * s));
		p.drawRoundedRect(QRectF(at(2, 22), QSizeF(26 * s, 20 * s)), 2 * s, 2 * s);
		p.setPen(QPen(kBodyEdge, 1.5 * s));
		p.setBrush(kBody);
		p.drawRoundedRect(QRectF(at(28, 8), QSizeF(116 * s, 48 * s)), 12 * s, 12 * s);
		pulse(at(100, 32), 14 * s, 2.5 * s);
		p.setPen(Qt::NoPen);
		p.setBrush(accent);
		p.drawEllipse(at(100, 32), 10 * s, 10 * s);
		p.setBrush(Qt::NoBrush);
		p.setPen(QPen(kOutline, 1.8 * s));
		p.drawEllipse(at(130, 32), 4 * s, 4 * s);
		return;
	}

	// The Signet: 72 x 116 in the design, drawn 112 high.
	qreal ds = s * 112.0 / 116.0;
	auto signetOrigin = [&](qreal left) { return QPointF(left, (height() - 116 * ds) / 2); };

	if (m_kind == NoDevice) {
		// Signet (72), 18, arrow (40), 18, computer (56).
		qreal total = (72 + 18 + 40 + 18 + 56) * s;
		qreal left = (width() - total) / 2;
		QPointF o = signetOrigin(left);
		auto at = [&](qreal x, qreal y) { return QPointF(o.x() + x * ds, o.y() + y * ds); };
		QPen dash(kDashed, 2 * ds);
		dash.setDashPattern({2.0, 1.5});
		p.setPen(dash);
		p.setBrush(Qt::NoBrush);
		p.drawRoundedRect(QRectF(at(24, 2), QSizeF(24 * ds, 18 * ds)), 3 * ds, 3 * ds);
		dash.setDashPattern({2.5, 2.0});
		p.setPen(dash);
		p.drawRoundedRect(QRectF(at(8, 22), QSizeF(56 * ds, 90 * ds)), 16 * ds, 16 * ds);
		dash.setDashPattern({2.0, 1.5});
		p.setPen(dash);
		p.drawEllipse(at(36, 76), 11 * ds, 11 * ds);

		// The arrow.
		qreal ax = left + (72 + 18) * s;
		qreal ay = height() / 2.0;
		QPen arrow(c.textFaint, 2 * s, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
		p.setPen(arrow);
		p.drawLine(QPointF(ax + 2 * s, ay), QPointF(ax + 32 * s, ay));
		QPainterPath head;
		head.moveTo(ax + 24 * s, ay - 8 * s);
		head.lineTo(ax + 32 * s, ay);
		head.lineTo(ax + 24 * s, ay + 8 * s);
		p.drawPath(head);

		// The computer: a 24 x 24 icon drawn 56 wide.
		qreal cs = 56 * s / 24.0;
		QPointF co(ax + (40 + 18) * s, (height() - 56 * s) / 2);
		auto cat = [&](qreal x, qreal y) { return QPointF(co.x() + x * cs, co.y() + y * cs); };
		p.setPen(QPen(c.textSoft, 1.4 * cs, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
		p.drawRoundedRect(QRectF(cat(3, 5), QSizeF(18 * cs, 12 * cs)), 2 * cs, 2 * cs);
		p.drawLine(cat(8, 21), cat(16, 21));
		p.drawLine(cat(12, 17), cat(12, 21));
		p.drawLine(cat(9.5, 10), cat(14.5, 10));
		return;
	}

	bool waiting = m_kind == SignetWaiting;
	QPointF o = signetOrigin((width() - 72 * ds) / 2);
	auto at = [&](qreal x, qreal y) { return QPointF(o.x() + x * ds, o.y() + y * ds); };
	p.setBrush(Qt::NoBrush);
	p.setPen(QPen(kOutline, 2 * ds));
	p.drawRoundedRect(QRectF(at(24, 2), QSizeF(24 * ds, 18 * ds)), 3 * ds, 3 * ds);
	p.drawLine(at(30, 10), at(34, 10));
	p.drawLine(at(38, 10), at(42, 10));
	p.setPen(QPen(kBodyEdge, 1.5 * ds));
	p.setBrush(kBody);
	p.drawRoundedRect(QRectF(at(8, 22), QSizeF(56 * ds, 90 * ds)), 16 * ds, 16 * ds);
	QColor led = waiting ? accent : (m_kind == SignetAlert ? c.danger : c.success);
	p.setPen(Qt::NoPen);
	p.setBrush(led);
	p.drawEllipse(at(36, 40), 3.2 * ds, 3.2 * ds);
	if (waiting) {
		pulse(at(36, 76), 15 * ds, 2.5 * ds);
	}
	p.setPen(Qt::NoPen);
	p.setBrush(waiting ? accent : kButtonIdle);
	p.drawEllipse(at(36, 76), 11 * ds, 11 * ds);
}

// ---- UnlockSteps ----

UnlockSteps::UnlockSteps(QWidget *parent) :
	QWidget(parent),
	m_current(0)
{
	setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	setFixedHeight(Theme::px(24));
	setAccessibleName("Unlock steps");
}

void UnlockSteps::setSteps(const QStringList &labels, int current)
{
	m_labels = labels;
	m_current = current;
	QStringList parts;
	for (int i = 0; i < labels.size(); i++) {
		QString state = i < current ? "done" : (i == current ? "now" : "next");
		parts << QString("%1 (%2)").arg(labels.at(i), state);
	}
	setAccessibleDescription(parts.join(", "));
	updateGeometry();
	update();
}

QSize UnlockSteps::sizeHint() const
{
	return QSize(Theme::px(396), Theme::px(24));
}

QSize UnlockSteps::minimumSizeHint() const
{
	QFontMetrics fm(Theme::font(12, QFont::DemiBold));
	int w = 0;
	for (const QString &l : m_labels) {
		w += Theme::px(24 + 8) + fm.horizontalAdvance(l) + Theme::px(8 + 12 + 8);
	}
	return QSize(w, Theme::px(24));
}

void UnlockSteps::paintEvent(QPaintEvent *event)
{
	Q_UNUSED(event);
	if (m_labels.isEmpty()) {
		return;
	}
	const Theme::Palette &c = Theme::colors();
	QColor accent = Theme::accent();
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	QFont labelFont = Theme::font(12, QFont::DemiBold);
	QFont numberFont = Theme::font(12, QFont::Bold);
	QFontMetrics fm(labelFont);
	int dot = Theme::px(24);
	int gap = Theme::px(8);
	int n = m_labels.size();
	int fixed = 0;
	for (const QString &l : m_labels) {
		fixed += dot + gap + fm.horizontalAdvance(l);
	}
	fixed += (n - 1) * gap * 2;
	int lineW = n > 1 ? qMax(Theme::px(12), (width() - fixed) / (n - 1)) : 0;
	qreal x = 0;
	qreal mid = height() / 2.0;
	for (int i = 0; i < n; i++) {
		bool done = i < m_current;
		bool now = i == m_current;
		QColor fill = done ? withAlpha(c.success, 0.18) : (now ? withAlpha(accent, 0.18) : QColor(Qt::transparent));
		QColor ink = done ? c.success : (now ? accent : c.textFaint);
		QColor edge = done ? withAlpha(c.success, 0.5) : (now ? accent : c.buttonBorder);
		QRectF circle(x + 0.75, 0.75, dot - 1.5, dot - 1.5);
		p.setPen(QPen(edge, Theme::scale() * 1.5));
		p.setBrush(fill);
		p.drawEllipse(circle);
		if (done) {
			qreal s = dot / 24.0;
			QPainterPath tick;
			tick.moveTo(x + 7.5 * s, 12.3 * s);
			tick.lineTo(x + 10.6 * s, 15.4 * s);
			tick.lineTo(x + 16.8 * s, 8.8 * s);
			p.setBrush(Qt::NoBrush);
			p.setPen(QPen(ink, 2 * s, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
			p.drawPath(tick);
		} else {
			p.setFont(numberFont);
			p.setPen(ink);
			p.drawText(circle, Qt::AlignCenter, QString::number(i + 1));
		}
		x += dot + gap;
		int lw = fm.horizontalAdvance(m_labels.at(i));
		p.setFont(labelFont);
		p.setPen(done || now ? c.text : c.textFaint);
		p.drawText(QRectF(x, 0, lw + 2, height()), Qt::AlignLeft | Qt::AlignVCenter, m_labels.at(i));
		x += lw + gap;
		if (i < n - 1) {
			p.setPen(Qt::NoPen);
			p.setBrush(done ? withAlpha(c.success, 0.6) : c.cardBorder);
			p.drawRect(QRectF(x, mid - Theme::scale() * 0.75, lineW, Theme::scale() * 1.5));
			x += lineW + gap;
		}
	}
}

// ---- UnlockCountdown ----

UnlockCountdown::UnlockCountdown(QWidget *parent) :
	QWidget(parent),
	m_total(10),
	m_left(10)
{
	setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
}

void UnlockCountdown::setTotal(int seconds)
{
	m_total = qMax(1, seconds);
	m_left = m_total;
	update();
}

void UnlockCountdown::setLeft(int seconds)
{
	m_left = qBound(0, seconds, m_total);
	setAccessibleName(QString("%1 seconds left").arg(m_left));
	update();
}

QSize UnlockCountdown::sizeHint() const
{
	QFontMetrics fm(Theme::font(13));
	int textW = qMax(fm.horizontalAdvance("seconds left"), fm.horizontalAdvance("before it stops waiting"));
	return QSize(Theme::px(44 + 14) + textW + Theme::px(2), qMax(Theme::px(44), fm.height() * 2));
}

void UnlockCountdown::paintEvent(QPaintEvent *event)
{
	Q_UNUSED(event);
	const Theme::Palette &c = Theme::colors();
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	int ring = Theme::px(44);
	QRectF box(0, (height() - ring) / 2.0, ring, ring);
	qreal w = 3.5 * Theme::scale();
	QRectF arc = box.adjusted(w / 2 + Theme::px(1), w / 2 + Theme::px(1), -w / 2 - Theme::px(1), -w / 2 - Theme::px(1));
	p.setBrush(Qt::NoBrush);
	p.setPen(QPen(Theme::colors().cardBorder, w));
	p.drawEllipse(arc);
	QPen pen(Theme::accent(), w);
	pen.setCapStyle(Qt::RoundCap);
	p.setPen(pen);
	qreal part = m_left / (qreal)m_total;
	if (part > 0) {
		p.drawArc(arc, 90 * 16, (int)(-360 * 16 * part));
	}
	p.setPen(c.text);
	p.setFont(Theme::font(14, QFont::Bold));
	p.drawText(box, Qt::AlignCenter, QString::number(m_left));
	QFont f = Theme::font(13);
	QFontMetrics fm(f);
	p.setFont(f);
	p.setPen(c.textSoft);
	QRectF text(ring + Theme::px(14), 0, width() - ring - Theme::px(14), height());
	p.drawText(text, Qt::AlignLeft | Qt::AlignVCenter, "seconds left\nbefore it stops waiting");
}

// ---- UnlockProgress ----

UnlockProgress::UnlockProgress(QWidget *parent) :
	QProgressBar(parent)
{
	setTextVisible(false);
	setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	setFixedHeight(Theme::px(8));
	setRange(0, 1);
	setValue(0);
}

QSize UnlockProgress::sizeHint() const
{
	return QSize(Theme::px(396), Theme::px(8));
}

QSize UnlockProgress::minimumSizeHint() const
{
	return QSize(Theme::px(40), Theme::px(8));
}

void UnlockProgress::paintEvent(QPaintEvent *event)
{
	Q_UNUSED(event);
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	p.setPen(Qt::NoPen);
	qreal r = height() / 2.0;
	p.setBrush(Theme::colors().panelBorder);
	p.drawRoundedRect(QRectF(rect()), r, r);
	int span = maximum() - minimum();
	qreal part = span > 0 ? (value() - minimum()) / (qreal)span : 0;
	part = qBound(0.0, part, 1.0);
	if (part > 0) {
		p.setBrush(Theme::accent());
		p.drawRoundedRect(QRectF(0, 0, qMax((qreal)height(), width() * part), height()), r, r);
	}
}

// ---- UnlockField ----

UnlockField::UnlockField(Kind kind, QWidget *parent) :
	QWidget(parent),
	m_showButton(nullptr),
	m_error(false)
{
	const Theme::Palette &c = Theme::colors();
	setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	setFixedHeight(Theme::px(48));
	setCursor(Qt::IBeamCursor);

	m_edit = new QLineEdit();
	m_edit->setFrame(false);
	QColor accent = Theme::accent();
	QString family;
	int size = 16;
	if (kind == Code) {
		family = QFontDatabase::systemFont(QFontDatabase::FixedFont).family();
		size = 14;
	}
	m_edit->setStyleSheet(QString("QLineEdit { background: transparent; border: none; padding: 0; color: %1;"
				      " font-size: %2px; %3 selection-background-color: %4; selection-color: %5 }")
			      .arg(c.text.name()).arg(Theme::px(size))
			      .arg(family.isEmpty() ? QString() : QString("font-family: \"%1\";").arg(family))
			      .arg(accent.name()).arg(c.onAccent.name()));
	QPalette pal = m_edit->palette();
	pal.setColor(QPalette::PlaceholderText, c.textFaint);
	m_edit->setPalette(pal);
	m_edit->installEventFilter(this);

	QHBoxLayout *l = new QHBoxLayout(this);
	l->setSpacing(Theme::px(4));
	l->addWidget(m_edit, 1);
	if (kind == Password) {
		m_edit->setEchoMode(QLineEdit::Password);
		m_showButton = new ThemeButton(QString(), ThemeButton::Plain);
		m_showButton->setIconName("eye");
		m_showButton->setMetrics(36, 9, 13, 0);
		m_showButton->setFocusPolicy(Qt::TabFocus);
		connect(m_showButton, SIGNAL(clicked()), this, SLOT(toggleShow()));
		l->addWidget(m_showButton);
		l->setContentsMargins(Theme::px(14), 0, Theme::px(6), 0);
		toggleShow();
		toggleShow();
	} else {
		l->setContentsMargins(Theme::px(14), 0, Theme::px(14), 0);
	}
}

void UnlockField::toggleShow()
{
	if (!m_showButton) {
		return;
	}
	bool shown = m_edit->echoMode() == QLineEdit::Normal;
	m_edit->setEchoMode(shown ? QLineEdit::Password : QLineEdit::Normal);
	QString label = shown ? "Show password" : "Hide password";
	m_showButton->setToolTip(label);
	m_showButton->setAccessibleName(label);
}

void UnlockField::setError(bool error)
{
	m_error = error;
	update();
}

QSize UnlockField::sizeHint() const
{
	return QSize(Theme::px(396), Theme::px(48));
}

void UnlockField::mousePressEvent(QMouseEvent *event)
{
	Q_UNUSED(event);
	m_edit->setFocus();
}

bool UnlockField::eventFilter(QObject *watched, QEvent *event)
{
	if (watched == m_edit && (event->type() == QEvent::FocusIn || event->type() == QEvent::FocusOut ||
				  event->type() == QEvent::EnabledChange)) {
		update();
	}
	return QWidget::eventFilter(watched, event);
}

void UnlockField::paintEvent(QPaintEvent *event)
{
	Q_UNUSED(event);
	const Theme::Palette &c = Theme::colors();
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	QColor border = c.fieldBorder;
	if (m_error) {
		border = c.danger;
	} else if (m_edit->hasFocus()) {
		border = Theme::mix(Theme::accent(), c.field, 0.55);
	}
	p.setPen(QPen(border, 1));
	p.setBrush(c.field);
	p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), Theme::px(12), Theme::px(12));
}

// ---- LinkButton ----

LinkButton::LinkButton(const QString &text, QWidget *parent) :
	QAbstractButton(parent),
	m_hover(false),
	m_soft(false)
{
	setText(text);
	setCursor(Qt::PointingHandCursor);
	setFocusPolicy(Qt::StrongFocus);
	setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
}

QSize LinkButton::sizeHint() const
{
	QFontMetrics fm(Theme::font(13, QFont::DemiBold));
	return QSize(fm.horizontalAdvance(text()) + Theme::px(4), qMax(fm.height(), Theme::px(24)));
}

void LinkButton::enterEvent(QEnterEvent *event)
{
	m_hover = true;
	update();
	QAbstractButton::enterEvent(event);
}

void LinkButton::leaveEvent(QEvent *event)
{
	m_hover = false;
	update();
	QAbstractButton::leaveEvent(event);
}

void LinkButton::paintEvent(QPaintEvent *event)
{
	Q_UNUSED(event);
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	QFont f = Theme::font(13, m_soft ? QFont::Normal : QFont::DemiBold);
	f.setUnderline(m_hover || hasFocus());
	p.setFont(f);
	QColor ink = m_soft ? Theme::colors().textSoft : Theme::accent();
	if (!isEnabled()) {
		ink = Theme::colors().textFaint;
	} else if (m_hover) {
		ink = m_soft ? Theme::colors().text : ink.lighter(110);
	}
	p.setPen(ink);
	p.drawText(rect(), Qt::AlignCenter, text());
}

// ---- UnlockWaitPanel ----

UnlockWaitPanel::UnlockWaitPanel(QWidget *parent) :
	QWidget(parent)
{
	QVBoxLayout *l = new QVBoxLayout(this);
	l->setContentsMargins(0, 0, 0, 0);
	l->setSpacing(Theme::px(18));
	QVBoxLayout *words = new QVBoxLayout();
	words->setSpacing(Theme::px(8));
	m_title = UnlockPage::titleLabel(QString());
	m_text = UnlockPage::textLabel(QString());
	words->addWidget(m_title);
	words->addWidget(m_text);
	l->addLayout(words);
	m_countdown = new UnlockCountdown();
	l->addWidget(m_countdown, 0, Qt::AlignHCenter);
	ThemeButton *cancel = new ThemeButton("Cancel", ThemeButton::Outline);
	cancel->setMetrics(40, 10, 14, 18);
	cancel->setHint("Esc");
	cancel->setToolTip("Stop waiting (Esc)");
	l->addWidget(cancel, 0, Qt::AlignHCenter);
	connect(cancel, SIGNAL(clicked()), this, SIGNAL(cancelRequested()));
	// Only while this panel is shown.
	QShortcut *esc = new QShortcut(QKeySequence(Qt::Key_Escape), this);
	esc->setContext(Qt::WindowShortcut);
	connect(esc, SIGNAL(activated()), this, SIGNAL(cancelRequested()));
}

void UnlockWaitPanel::setText(const QString &title, const QString &text)
{
	m_title->setText(title);
	m_text->setText(text);
}

void UnlockWaitPanel::setTotal(int seconds)
{
	m_countdown->setTotal(seconds);
	m_countdown->setLeft(seconds);
}

void UnlockWaitPanel::setLeft(int seconds)
{
	m_countdown->setLeft(seconds);
}

void UnlockWaitPanel::follow(ButtonWaitWidget *wait)
{
	setTotal(wait->timeLeft());
	connect(wait, &ButtonWaitWidget::timeLeftChanged, this, &UnlockWaitPanel::setLeft);
	connect(this, &UnlockWaitPanel::cancelRequested, wait, &ButtonWaitWidget::cancel);
}

// ---- UnlockPage ----

namespace {

class UnlockCard : public QWidget
{
public:
	explicit UnlockCard(QWidget *parent = nullptr) : QWidget(parent)
	{
		setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
		setMaximumWidth(Theme::px(460));
	}
	QSize sizeHint() const override
	{
		QSize s = QWidget::sizeHint();
		return QSize(Theme::px(460), s.height());
	}
	static int shadowRoom()
	{
		return Theme::px(8);
	}
protected:
	void paintEvent(QPaintEvent *event) override
	{
		Q_UNUSED(event);
		QPainter p(this);
		p.setRenderHint(QPainter::Antialiasing);
		qreal r = Theme::px(22);
		// A soft shadow under the card, in the room left for it at the
		// bottom (see shadowRoom()).
		QRectF card = QRectF(rect()).adjusted(0, 0, 0, -shadowRoom());
		for (int i = 6; i >= 1; i--) {
			QColor sh(0, 0, 0, Theme::isLight() ? 10 - i : 14 - i * 2);
			p.setPen(Qt::NoPen);
			p.setBrush(sh);
			qreal grow = i * shadowRoom() / 6.0;
			p.drawRoundedRect(card.adjusted(grow / 3, grow, -grow / 3, grow), r, r);
		}
		p.setPen(QPen(Theme::colors().panelBorder, 1));
		p.setBrush(Theme::colors().panel);
		p.drawRoundedRect(card.adjusted(0.5, 0.5, -0.5, -0.5), r, r);
	}
};

class Brand : public QWidget
{
public:
	explicit Brand(QWidget *parent = nullptr) : QWidget(parent)
	{
		setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
		setAccessibleName("Signet Vibe");
	}
	QSize sizeHint() const override
	{
		QFontMetrics fm(Theme::font(18, QFont::Bold));
		return QSize(Theme::px(30 + 10) + fm.horizontalAdvance("Signet Vibe") + Theme::px(2), Theme::px(30));
	}
protected:
	void paintEvent(QPaintEvent *event) override
	{
		Q_UNUSED(event);
		QPainter p(this);
		p.setRenderHint(QPainter::Antialiasing);
		p.drawPixmap(0, 0, Theme::brandPixmap(30));
		p.setFont(Theme::font(18, QFont::Bold));
		p.setPen(Theme::colors().text);
		p.drawText(QRect(Theme::px(40), 0, width() - Theme::px(40), height()), Qt::AlignLeft | Qt::AlignVCenter, "Signet Vibe");
	}
};

}

UnlockPage::UnlockPage(QWidget *parent) :
	QWidget(parent),
	m_corner(nullptr)
{
	QVBoxLayout *outer = new QVBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);
	QScrollArea *scroll = new QScrollArea();
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setWidgetResizable(true);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	scroll->setStyleSheet("QScrollArea { background: transparent; border: none; }");
	outer->addWidget(scroll);

	QWidget *content = new QWidget();
	content->setAutoFillBackground(false);
	QVBoxLayout *column = new QVBoxLayout(content);
	column->setContentsMargins(Theme::px(20), Theme::px(24), Theme::px(20), Theme::px(24));
	column->setSpacing(Theme::px(18));
	column->addStretch(1);
	column->addWidget(new Brand(), 0, Qt::AlignHCenter);

	UnlockCard *card = new UnlockCard();
	m_body = new QVBoxLayout(card);
	m_body->setContentsMargins(Theme::px(32), Theme::px(32), Theme::px(32), Theme::px(28) + UnlockCard::shadowRoom());
	m_body->setSpacing(Theme::px(22));
	QHBoxLayout *cardRow = new QHBoxLayout();
	cardRow->addStretch(1);
	cardRow->addWidget(card, 100);
	cardRow->addStretch(1);
	column->addLayout(cardRow);

	m_footer = smallLabel(footerText(g_footerMinutes));
	m_footer->setMaximumWidth(Theme::px(460));
	m_footer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
	QHBoxLayout *footerRow = new QHBoxLayout();
	footerRow->addStretch(1);
	footerRow->addWidget(m_footer, 100);
	footerRow->addStretch(1);
	column->addLayout(footerRow);
	column->addStretch(1);
	scroll->setWidget(content);
	// setWidget() turns this on; the page paints the background itself.
	content->setAutoFillBackground(false);
	scroll->viewport()->setAutoFillBackground(false);
}

void UnlockPage::paintEvent(QPaintEvent *event)
{
	Q_UNUSED(event);
	QPainter p(this);
	p.fillRect(rect(), Theme::colors().window);
}

void UnlockPage::resizeEvent(QResizeEvent *event)
{
	QWidget::resizeEvent(event);
	placeCorner();
}

void UnlockPage::setCorner(QWidget *corner)
{
	delete m_corner;
	m_corner = corner;
	if (corner) {
		corner->setParent(this);
		placeCorner();
		corner->show();
		corner->raise();
	}
}

void UnlockPage::placeCorner()
{
	if (!m_corner) {
		return;
	}
	m_corner->adjustSize();
	QSize size = m_corner->sizeHint();
	int margin = Theme::px(14);
	m_corner->setGeometry(width() - size.width() - margin, margin, size.width(), size.height());
}

void UnlockPage::setFooter(const QString &text)
{
	m_footer->setText(text);
	m_footer->setVisible(!text.isEmpty());
}

QString UnlockPage::footerText(int autoLockMinutes)
{
	QString text = "Signet Vibe works fully offline. Your passwords stay on the device";
	if (autoLockMinutes <= 0) {
		return text + ".";
	}
	return text + QString(", and it locks itself after %1 %2 without use.")
	       .arg(autoLockMinutes).arg(autoLockMinutes == 1 ? "minute" : "minutes");
}

void UnlockPage::setFooterMinutes(int autoLockMinutes)
{
	g_footerMinutes = autoLockMinutes;
}

static QLabel *makeLabel(const QString &text, qreal size, int weight, const QColor &color, Qt::Alignment align)
{
	QLabel *l = new QLabel(text);
	Theme::styleLabel(l, size, weight, color);
	l->setWordWrap(true);
	l->setAlignment(align | Qt::AlignVCenter);
	l->setTextFormat(Qt::PlainText);
	return l;
}

QLabel *UnlockPage::titleLabel(const QString &text, Qt::Alignment align)
{
	QLabel *l = makeLabel(text, 24, 700, Theme::colors().text, align);
	l->setAccessibleName(text);
	return l;
}

QLabel *UnlockPage::textLabel(const QString &text, Qt::Alignment align)
{
	return makeLabel(text, 14, 400, Theme::colors().textSoft, align);
}

QLabel *UnlockPage::smallLabel(const QString &text, Qt::Alignment align)
{
	return makeLabel(text, 12, 400, Theme::colors().textFaint, align);
}

// ---- UnlockStatusPage ----

UnlockStatusPage::UnlockStatusPage(UnlockArt::Kind art, const QString &title, const QString &text,
				   QWidget *parent) :
	UnlockPage(parent)
{
	m_steps = new UnlockSteps();
	m_steps->hide();
	body()->addWidget(m_steps);
	m_art = new UnlockArt(art);
	body()->addWidget(m_art);

	QVBoxLayout *words = new QVBoxLayout();
	words->setSpacing(Theme::px(8));
	m_title = titleLabel(title);
	m_text = textLabel(text);
	m_text->setVisible(!text.isEmpty());
	m_note = smallLabel(QString());
	m_note->hide();
	words->addWidget(m_title);
	words->addWidget(m_text);
	words->addWidget(m_note);
	body()->addLayout(words);

	m_extra = new QWidget();
	m_extraLayout = new QVBoxLayout(m_extra);
	m_extraLayout->setContentsMargins(0, 0, 0, 0);
	m_extraLayout->setSpacing(Theme::px(12));
	m_extra->hide();
	body()->addWidget(m_extra);
}

void UnlockStatusPage::setArt(UnlockArt::Kind art)
{
	m_art->setKind(art);
}

void UnlockStatusPage::setTitle(const QString &title)
{
	m_title->setText(title);
	m_title->setAccessibleName(title);
}

void UnlockStatusPage::setText(const QString &text)
{
	m_text->setText(text);
	m_text->setVisible(!text.isEmpty());
}

void UnlockStatusPage::setNote(const QString &note)
{
	m_note->setText(note);
	m_note->setVisible(!note.isEmpty());
}

void UnlockStatusPage::setSteps(const QStringList &labels, int current)
{
	m_steps->setSteps(labels, current);
	m_steps->setVisible(!labels.isEmpty());
}

UnlockProgress *UnlockStatusPage::addProgress()
{
	UnlockProgress *bar = new UnlockProgress();
	m_extraLayout->addWidget(bar);
	m_extra->show();
	return bar;
}

ThemeButton *UnlockStatusPage::addButton(const QString &text, bool primary)
{
	ThemeButton *b = new ThemeButton(text, primary ? ThemeButton::Primary : ThemeButton::Outline);
	b->setMetrics(primary ? 48 : 44, 12, primary ? 15 : 14, 16);
	b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	m_extraLayout->addWidget(b);
	m_extra->show();
	return b;
}

LinkButton *UnlockStatusPage::addLink(const QString &text)
{
	LinkButton *link = new LinkButton(text);
	m_extraLayout->addWidget(link, 0, Qt::AlignHCenter);
	m_extra->show();
	return link;
}

// ---- ButtonWaitPage ----

ButtonWaitPage::ButtonWaitPage(const QString &action, bool longPress, QWidget *parent) :
	UnlockPage(parent)
{
	body()->addWidget(new UnlockArt(UnlockArt::SignetWaiting));
	// It keeps the time and reports the end; this page shows it.
	m_wait = new ButtonWaitWidget(action, longPress, this);
	m_wait->hide();
	UnlockWaitPanel *panel = new UnlockWaitPanel();
	QString what = m_wait->action();
	QString text = longPress ?
		       QString("Hold it for about 2 seconds to %1. Its light blinks while it waits.").arg(what) :
		       QString("Press it once to %1. Its light blinks while it waits.").arg(what);
	panel->setText(m_wait->title(), text);
	panel->follow(m_wait);
	body()->addWidget(panel);
}

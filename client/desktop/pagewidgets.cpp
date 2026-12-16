#include "pagewidgets.h"

#include "theme.h"

#include <QBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QResizeEvent>

namespace PageUi {

QLabel *makeLabel(const QString &text, qreal size, int weight, const QColor &color, bool wrap)
{
	QLabel *l = new QLabel(text);
	Theme::styleLabel(l, size, weight, color);
	l->setTextFormat(Qt::PlainText);
	l->setWordWrap(wrap);
	return l;
}

QLabel *iconLabel(const QString &icon, const QColor &color, int size)
{
	QLabel *l = new QLabel();
	l->setPixmap(Theme::pixmap(icon, color, size));
	l->setFixedSize(Theme::px(size), Theme::px(size));
	return l;
}

QLabel *sectionTitle(const QString &text, const QColor &color)
{
	return makeLabel(text, 16, 700, color);
}

void styleBadge(QLabel *badge, const QColor &color)
{
	const Theme::Palette &c = Theme::colors();
	badge->setStyleSheet(QString("font-size: %1px; font-weight: 700; color: %2; background: %3; "
				     "border-radius: %4px; padding: 0 %5px")
			     .arg(Theme::px(11)).arg(color.name())
			     .arg(Theme::mix(color, c.panel, 0.16).name())
			     .arg(Theme::px(11)).arg(Theme::px(8)));
}

ThemeButton *rowButton(const QString &text, ThemeButton::Kind kind)
{
	ThemeButton *b = new ThemeButton(text, kind);
	b->setMetrics(36, 10, 13, 14);
	return b;
}

void styleField(QWidget *field)
{
	const Theme::Palette &c = Theme::colors();
	QColor accent = Theme::accent();
	field->setStyleSheet(QString("QLineEdit, QSpinBox { background: %1; border: 1px solid %2; border-radius: %3px; "
				     "color: %4; padding: 0 %5px; font-size: %6px; selection-background-color: %7; "
				     "selection-color: %8 } "
				     "QLineEdit:focus, QSpinBox:focus { border: 1px solid %9 } "
				     "QLineEdit:disabled, QSpinBox:disabled { color: %10 }")
			     .arg(c.panel.name()).arg(c.buttonBorder.name()).arg(Theme::px(9))
			     .arg(c.text.name()).arg(Theme::px(9)).arg(Theme::px(13))
			     .arg(accent.name()).arg(c.onAccent.name())
			     .arg(Theme::mix(accent, c.panel, 0.7).name()).arg(c.textFaint.name()));
}

// ---- Panel ----

Panel::Panel(bool danger, QWidget *parent) :
	QWidget(parent),
	m_danger(danger)
{
}

void Panel::paintEvent(QPaintEvent *event)
{
	Q_UNUSED(event);
	const Theme::Palette &c = Theme::colors();
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	p.setPen(QPen(m_danger ? c.dangerLine : c.panelBorder, 1));
	p.setBrush(c.panel);
	p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), Theme::px(18), Theme::px(18));
}

// ---- SettingRow ----

SettingRow::SettingRow(bool divider, bool above, QWidget *parent) :
	QWidget(parent),
	m_divider(divider),
	m_above(above)
{
}

void SettingRow::setDivider(bool divider)
{
	m_divider = divider;
	update();
}

void SettingRow::paintEvent(QPaintEvent *event)
{
	Q_UNUSED(event);
	if (!m_divider) {
		return;
	}
	QPainter p(this);
	p.fillRect(QRect(0, m_above ? 0 : height() - 1, width(), 1), Theme::colors().line);
}

// ---- ResponsiveRow ----

ResponsiveRow::ResponsiveRow(int minColumn, int gap, int rowGap, QWidget *parent) :
	QWidget(parent),
	m_minColumn(minColumn),
	m_gap(gap),
	m_rowGap(rowGap)
{
	m_layout = new QBoxLayout(QBoxLayout::LeftToRight, this);
	m_layout->setContentsMargins(0, 0, 0, 0);
	m_layout->setSpacing(Theme::px(gap));
}

void ResponsiveRow::addWidget(QWidget *w)
{
	m_layout->addWidget(w, 1, Qt::AlignTop);
	m_widgets.append(w);
}

void ResponsiveRow::resizeEvent(QResizeEvent *event)
{
	QWidget::resizeEvent(event);
	int visible = 0;
	for (QWidget *w : m_widgets) {
		if (!w->isHidden()) {
			visible++;
		}
	}
	int need = visible * Theme::px(m_minColumn) + qMax(0, visible - 1) * Theme::px(m_gap);
	QBoxLayout::Direction d = (width() >= need) ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom;
	if (d != m_layout->direction()) {
		m_layout->setDirection(d);
		m_layout->setSpacing(Theme::px(d == QBoxLayout::LeftToRight ? m_gap : m_rowGap));
		updateGeometry();
	}
}

// ---- WrapRow ----

WrapRow::WrapRow(QWidget *left, QWidget *right, int minLeft, QWidget *parent) :
	QWidget(parent),
	m_right(right),
	m_minLeft(minLeft)
{
	m_layout = new QBoxLayout(QBoxLayout::LeftToRight, this);
	m_layout->setContentsMargins(0, 0, 0, 0);
	m_layout->setSpacing(Theme::px(12));
	m_layout->addWidget(left, 1);
	m_layout->addWidget(right, 0, Qt::AlignVCenter);
}

void WrapRow::resizeEvent(QResizeEvent *event)
{
	QWidget::resizeEvent(event);
	int need = Theme::px(m_minLeft) + Theme::px(12) + m_right->sizeHint().width();
	bool wide = width() >= need;
	QBoxLayout::Direction d = wide ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom;
	if (d != m_layout->direction()) {
		m_layout->setDirection(d);
		m_layout->setSpacing(Theme::px(wide ? 12 : 10));
		m_layout->setAlignment(m_right, wide ? Qt::AlignVCenter : Qt::AlignLeft);
		updateGeometry();
	}
}

// ---- ToggleSwitch ----

ToggleSwitch::ToggleSwitch(const QString &accessibleName, QWidget *parent) :
	QAbstractButton(parent),
	m_hover(false)
{
	setCheckable(true);
	setCursor(Qt::PointingHandCursor);
	setFocusPolicy(Qt::StrongFocus);
	setAccessibleName(accessibleName);
	setFixedSize(sizeHint());
}

QSize ToggleSwitch::sizeHint() const
{
	// Room around it for the focus ring.
	return QSize(Theme::px(46) + 6, Theme::px(26) + 6);
}

void ToggleSwitch::paintEvent(QPaintEvent *event)
{
	Q_UNUSED(event);
	const Theme::Palette &c = Theme::colors();
	QColor accent = Theme::accent();
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	QRectF track(3, 3, width() - 6, height() - 6);
	qreal r = track.height() / 2;
	QColor bg = isChecked() ? accent : c.buttonBorder;
	if (!isEnabled()) {
		bg = Theme::mix(bg, c.panel, 0.4);
	} else if (m_hover) {
		bg = Theme::mix(QColor(Qt::white), bg, 0.08);
	}
	p.setPen(Qt::NoPen);
	p.setBrush(bg);
	p.drawRoundedRect(track, r, r);
	qreal knob = Theme::px(20);
	qreal inset = (track.height() - knob) / 2;
	qreal x = isChecked() ? track.right() - inset - knob : track.left() + inset;
	p.setBrush(isChecked() ? c.onAccent : c.buttonText);
	p.drawEllipse(QRectF(x, track.top() + inset, knob, knob));
	if (hasFocus()) {
		p.setBrush(Qt::NoBrush);
		p.setPen(QPen(accent, 2));
		p.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), r + 2, r + 2);
	}
}

void ToggleSwitch::enterEvent(QEvent *event)
{
	m_hover = true;
	update();
	QAbstractButton::enterEvent(event);
}

void ToggleSwitch::leaveEvent(QEvent *event)
{
	m_hover = false;
	update();
	QAbstractButton::leaveEvent(event);
}

// ---- Segmented ----

Segmented::Segmented(const QStringList &labels, const QString &accessibleName, QWidget *parent) :
	QWidget(parent),
	m_labels(labels),
	m_name(accessibleName),
	m_current(0),
	m_hover(-1)
{
	setFocusPolicy(Qt::StrongFocus);
	setMouseTracking(true);
	setCursor(Qt::PointingHandCursor);
	setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
	updateAccessibleName();
}

void Segmented::setCurrent(int index)
{
	if (index < 0 || index >= m_labels.size() || index == m_current) {
		return;
	}
	m_current = index;
	updateAccessibleName();
	update();
	emit currentChanged(index);
}

void Segmented::updateAccessibleName()
{
	setAccessibleName(m_name + ": " + m_labels.value(m_current));
}

QList<QRect> Segmented::segmentRects() const
{
	QList<QRect> list;
	QFontMetrics fm(Theme::font(13, QFont::DemiBold));
	int x = Theme::px(3) + 1;
	int y = Theme::px(3) + 1;
	int h = Theme::px(32);
	for (const QString &label : m_labels) {
		int w = fm.horizontalAdvance(label) + Theme::px(24);
		list.append(QRect(x, y, w, h));
		x += w;
	}
	return list;
}

QSize Segmented::sizeHint() const
{
	QList<QRect> rects = segmentRects();
	int w = rects.isEmpty() ? 0 : rects.last().right() + 1;
	return QSize(w + Theme::px(3) + 1, Theme::px(32) + (Theme::px(3) + 1) * 2);
}

QSize Segmented::minimumSizeHint() const
{
	return sizeHint();
}

int Segmented::segmentAt(const QPoint &pos) const
{
	QList<QRect> rects = segmentRects();
	for (int i = 0; i < rects.size(); i++) {
		if (rects.at(i).contains(pos)) {
			return i;
		}
	}
	return -1;
}

void Segmented::paintEvent(QPaintEvent *event)
{
	Q_UNUSED(event);
	const Theme::Palette &c = Theme::colors();
	QColor accent = Theme::accent();
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	p.setPen(QPen(c.fieldBorder, 1));
	p.setBrush(c.field);
	p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), Theme::px(11), Theme::px(11));
	QList<QRect> rects = segmentRects();
	p.setFont(Theme::font(13, QFont::DemiBold));
	for (int i = 0; i < rects.size(); i++) {
		QRectF r = rects.at(i);
		bool on = (i == m_current);
		if (on || i == m_hover) {
			p.setPen(Qt::NoPen);
			p.setBrush(on ? accent : c.hover);
			p.drawRoundedRect(r, Theme::px(8), Theme::px(8));
		}
		p.setPen(on ? c.onAccent : (i == m_hover ? c.text : c.buttonText));
		p.drawText(r, Qt::AlignCenter, m_labels.at(i));
		if (on && hasFocus()) {
			p.setBrush(Qt::NoBrush);
			p.setPen(QPen(c.text, 2));
			p.drawRoundedRect(r.adjusted(1, 1, -1, -1), Theme::px(7), Theme::px(7));
		}
	}
}

void Segmented::mousePressEvent(QMouseEvent *event)
{
	int i = segmentAt(event->pos());
	if (event->button() == Qt::LeftButton && i >= 0) {
		setCurrent(i);
	}
	QWidget::mousePressEvent(event);
}

void Segmented::mouseMoveEvent(QMouseEvent *event)
{
	int i = segmentAt(event->pos());
	if (i != m_hover) {
		m_hover = i;
		update();
	}
	QWidget::mouseMoveEvent(event);
}

void Segmented::leaveEvent(QEvent *event)
{
	m_hover = -1;
	update();
	QWidget::leaveEvent(event);
}

void Segmented::keyPressEvent(QKeyEvent *event)
{
	switch (event->key()) {
	case Qt::Key_Left:
	case Qt::Key_Up:
		setCurrent(m_current - 1);
		return;
	case Qt::Key_Right:
	case Qt::Key_Down:
		setCurrent(m_current + 1);
		return;
	default:
		break;
	}
	QWidget::keyPressEvent(event);
}

void Segmented::focusInEvent(QFocusEvent *event)
{
	update();
	QWidget::focusInEvent(event);
}

void Segmented::focusOutEvent(QFocusEvent *event)
{
	update();
	QWidget::focusOutEvent(event);
}

}

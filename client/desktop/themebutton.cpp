#include "themebutton.h"
#include "theme.h"

#include <QPainter>

ThemeButton::ThemeButton(const QString &text, Kind kind, QWidget *parent) :
	QAbstractButton(parent),
	m_kind(kind),
	m_height(36),
	m_radius(10),
	m_fontPx(13),
	m_padding(14),
	m_stretch(false),
	m_hover(false)
{
	setText(text);
	setCursor(Qt::PointingHandCursor);
	setFocusPolicy(Qt::StrongFocus);
	setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
}

QSize ThemeButton::sizeHint() const
{
	QFontMetrics fm(Theme::font(m_fontPx, QFont::DemiBold));
	int w = Theme::px(m_padding) * 2;
	if (!m_iconName.isEmpty()) {
		w += Theme::px(16);
		if (!text().isEmpty()) {
			w += Theme::px(8);
		}
	}
	w += fm.horizontalAdvance(text());
	if (!m_hint.isEmpty()) {
		w += Theme::px(10) + Theme::keyHintWidth(m_hint);
	}
	return QSize(w, Theme::px(m_height));
}

QSize ThemeButton::minimumSizeHint() const
{
	return QSize(Theme::px(m_height), Theme::px(m_height));
}

void ThemeButton::enterEvent(QEvent *event)
{
	m_hover = true;
	update();
	QAbstractButton::enterEvent(event);
}

void ThemeButton::leaveEvent(QEvent *event)
{
	m_hover = false;
	update();
	QAbstractButton::leaveEvent(event);
}

void ThemeButton::paintEvent(QPaintEvent *event)
{
	Q_UNUSED(event);
	const Theme::Palette &c = Theme::colors();
	QColor accent = Theme::accent();
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
	bool down = isDown();
	QColor fill = Qt::transparent;
	QColor border = Qt::transparent;
	QColor ink = c.text;
	switch (m_kind) {
	case Primary:
		fill = down ? accent.darker(115) : (m_hover ? accent.lighter(108) : accent);
		ink = c.onAccent;
		break;
	case Outline:
		border = c.buttonBorder;
		if (m_hover || down) {
			fill = c.hover;
		}
		break;
	case Soft:
		fill = (m_hover || down) ? c.hover : QColor("#252A32");
		border = QColor("#323842");
		break;
	case Plain:
		ink = c.textSoft;
		if (m_hover || down) {
			fill = c.hover;
			ink = c.text;
		}
		break;
	}
	if (!isEnabled()) {
		ink = c.textFaint;
		if (m_kind == Primary) {
			fill = Theme::mix(accent, c.window, 0.55);
			ink = c.onAccent;
		}
	}
	if (hasFocus()) {
		border = (m_kind == Primary) ? c.text : accent;
	}
	p.setPen(border.alpha() ? QPen(border, hasFocus() ? 2 : 1) : Qt::NoPen);
	p.setBrush(fill);
	p.drawRoundedRect(r, Theme::px(m_radius), Theme::px(m_radius));

	QFont f = Theme::font(m_fontPx, QFont::DemiBold);
	QFontMetrics fm(f);
	int pad = Theme::px(m_padding);
	int iconSize = m_iconName.isEmpty() ? 0 : Theme::px(16);
	int gap = (iconSize && !text().isEmpty()) ? Theme::px(8) : 0;
	int hintW = m_hint.isEmpty() ? 0 : Theme::keyHintWidth(m_hint);
	int textW = fm.horizontalAdvance(text());
	int contentW = iconSize + gap + textW;
	int x;
	if (m_stretch) {
		x = pad;
		textW = qMax(0, width() - pad * 2 - iconSize - gap - (hintW ? hintW + Theme::px(8) : 0));
	} else {
		int avail = width() - (hintW ? hintW + Theme::px(10) : 0);
		x = qMax(pad, (avail - contentW) / 2);
		if (hintW) {
			x = pad;
		}
	}
	if (iconSize) {
		QPixmap pm = Theme::pixmap(m_iconName, ink, 16);
		p.drawPixmap(QPointF(x, (height() - iconSize) / 2.0), pm);
		x += iconSize + gap;
	}
	p.setFont(f);
	p.setPen(ink);
	p.drawText(QRect(x, 0, textW + 1, height()), Qt::AlignLeft | Qt::AlignVCenter,
		   fm.elidedText(text(), Qt::ElideRight, textW + 1));
	if (hintW) {
		Theme::drawKeyHint(&p, QRectF(width() - pad - hintW + Theme::px(4), 0, hintW, height()), m_hint,
				   m_kind == Primary ? c.onAccent : c.textSoft);
	}
}

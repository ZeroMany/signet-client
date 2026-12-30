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
	if (!m_trailingIcon.isEmpty()) {
		w += Theme::px(6 + 14);
	}
	if (!m_hint.isEmpty()) {
		w += Theme::px(10) + Theme::keyHintWidth(m_hint);
	}
	return QSize(w, Theme::px(m_height));
}

QSize ThemeButton::minimumSizeHint() const
{
	return QSize(Theme::px(m_height), Theme::px(m_height));
}

void ThemeButton::enterEvent(QEnterEvent *event)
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
		fill = Theme::accentFill();
		fill = down ? fill.darker(115) : (m_hover ? fill.lighter(108) : fill);
		ink = Theme::onAccentFill();
		break;
	case Outline:
		border = c.buttonBorder;
		if (m_hover || down) {
			fill = c.hover;
		}
		break;
	case Soft:
		fill = (m_hover || down) ? c.hover : c.softFill;
		border = c.softBorder;
		break;
	case Plain:
		ink = c.textSoft;
		if (m_hover || down) {
			fill = c.hover;
			ink = c.text;
		}
		break;
	case Danger:
		border = c.dangerBorder;
		ink = c.danger;
		if (m_hover || down) {
			fill = Theme::mix(c.danger, c.window, 0.12);
		}
		break;
	case DangerPrimary:
		fill = down ? c.dangerFill.darker(115) : (m_hover ? c.dangerFill.lighter(108) : c.dangerFill);
		ink = Qt::white;
		break;
	}
	bool filled = (m_kind == Primary || m_kind == DangerPrimary);
	if (!isEnabled()) {
		ink = c.textFaint;
		if (m_kind == Primary) {
			fill = Theme::mix(Theme::accentFill(), c.window, 0.55);
			ink = Theme::onAccentFill();
			if (!Theme::isLight() && ink == QColor(Qt::white)) {
				ink = Theme::mix(ink, fill, 0.6);
			}
		} else if (m_kind == DangerPrimary) {
			fill = Theme::mix(c.dangerFill, c.panel, 0.4);
			ink = Theme::mix(QColor(Qt::white), fill, 0.6);
		}
	}
	if (hasFocus()) {
		border = filled ? c.text : accent;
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
	int trailW = m_trailingIcon.isEmpty() ? 0 : Theme::px(6 + 14);
	int textW = fm.horizontalAdvance(text());
	int contentW = iconSize + gap + textW + trailW;
	int x;
	if (m_stretch) {
		x = pad;
		textW = qMax(0, width() - pad * 2 - iconSize - gap - trailW - (hintW ? hintW + Theme::px(8) : 0));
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
	textW = qMin(textW, qMax(0, width() - x - pad - trailW));
	p.drawText(QRect(x, 0, textW + 1, height()), Qt::AlignLeft | Qt::AlignVCenter,
		   fm.elidedText(text(), Qt::ElideRight, textW + 1));
	if (trailW) {
		int size = Theme::px(14);
		p.drawPixmap(QPointF(x + textW + Theme::px(6), (height() - size) / 2.0), Theme::pixmap(m_trailingIcon, ink, 14));
	}
	if (hintW) {
		Theme::drawKeyHint(&p, QRectF(width() - pad - hintW + Theme::px(4), 0, hintW, height()), m_hint,
				   filled ? ink : c.textSoft);
	}
}

#include "strengthindicator.h"
#include "theme.h"
#include "hwkey/loginkey.h"

#include <QAccessible>
#include <QHelpEvent>
#include <QPainter>
#include <QStringList>
#include <QTextLayout>
#include <QToolTip>
#include <cmath>

namespace Strength {

namespace {

// Where each part of the bar starts and ends, in bits: Too weak below 40,
// Fair to 55, Good to 70, Strong after that (full at 100).
const double STEPS[] = {0, HwKey::MIN_PASSWORD_BITS, HwKey::GOOD_PASSWORD_BITS, HwKey::STRONG_PASSWORD_BITS, 100};

const char *const GLYPHS[] = {"abc", "ABC", "123", "#$&"};
const char *const NAMES[] = {"Lowercase", "Uppercase", "Numbers", "Symbols and spaces"};
const char *const SPOKEN[] = {"lowercase", "uppercase", "numbers", "symbols"};

// Design sizes.
const int CHIP_PAD = 9;
const int CHIP_INNER_GAP = 7;
const int CHIP_GAP = 6;
const int CHIP_FONT = 12;

QColor typeColor(int type)
{
	const Theme::Palette &c = Theme::colors();
	switch (type) {
	case HwKey::CHAR_UPPER:
		return c.charUpper;
	case HwKey::CHAR_DIGIT:
		return c.charDigit;
	case HwKey::CHAR_SYMBOL:
		return c.charSymbol;
	default:
		return c.text;
	}
}

QFont chipGlyphFont()
{
	QFont f = passwordFont(CHIP_FONT);
	f.setWeight(QFont::DemiBold);
	return f;
}

int chipWidth(int type, int count)
{
	QFontMetrics gm(chipGlyphFont());
	QFontMetrics nm(Theme::font(CHIP_FONT, QFont::DemiBold));
	return Theme::px(CHIP_PAD) * 2 + gm.horizontalAdvance(GLYPHS[type]) + Theme::px(CHIP_INNER_GAP) +
	       nm.horizontalAdvance(QString::number(count)) + 1;
}

} // namespace

Summary summarize(const QString &password, bool master)
{
	Summary s;
	s.counts = HwKey::countCharacters(password);
	s.empty = password.isEmpty();
	if (s.empty) {
		s.label = "No password yet";
		return s;
	}
	HwKey::PasswordStrength r = HwKey::ratePassword(password);
	s.bits = r.bits;
	s.rating = r.rating;
	s.label = r.label;
	if (master) {
		s.advice = r.advice;
	} else if (r.rating == HwKey::PASSWORD_TOO_WEAK) {
		// A saved password is the website's business: it can be saved
		// anyway, so it's only weak.
		s.label = "Weak";
	}
	return s;
}

QColor ratingColor(const Summary &s)
{
	const Theme::Palette &c = Theme::colors();
	if (s.empty) {
		return c.textSoft;
	}
	switch (s.rating) {
	case HwKey::PASSWORD_TOO_WEAK:
		return c.danger;
	case HwKey::PASSWORD_FAIR:
		return c.warning;
	default:
		return c.success;
	}
}

QString bitsText(const Summary &s)
{
	if (s.empty) {
		return QString();
	}
	return QString("about %1 bits").arg(qRound(s.bits));
}

QString lengthText(const Summary &s)
{
	if (s.empty) {
		return QString();
	}
	return QString("%1 %2").arg(s.counts.length).arg(s.counts.length == 1 ? "character" : "characters");
}

QString spokenText(const Summary &s)
{
	if (s.empty) {
		return s.label;
	}
	QStringList kinds;
	for (int t = 0; t < 4; t++) {
		kinds << QString("%1 %2").arg(s.counts.count[t]).arg(SPOKEN[t]);
	}
	QString text = "Password strength: " + s.label + ", " + bitsText(s) + ", " + lengthText(s) + ": " +
		       kinds.join(", ") + ".";
	if (!s.advice.isEmpty()) {
		text += " " + s.advice;
	}
	return text;
}

QColor characterColor(QChar c)
{
	return typeColor(HwKey::characterType(c));
}

QFont passwordFont(qreal designPx)
{
	QFont f = Theme::font(designPx, QFont::DemiBold);
	f.setFamily("monospace");
	f.setStyleHint(QFont::Monospace);
	return f;
}

int paintPassword(QPainter &p, const QRect &r, const QString &password, const QFont &font)
{
	QFontMetrics fm(font);
	const QString ellipsis = QString::fromUtf8("\u2026");
	int room = r.width();
	bool cut = fm.horizontalAdvance(password) > room;
	if (cut) {
		room -= fm.horizontalAdvance(ellipsis);
	}
	p.setFont(font);
	int x = r.left();
	for (int i = 0; i < password.size(); i++) {
		// A pair of surrogates (an emoji, say) is drawn as one.
		int n = (password.at(i).isHighSurrogate() && i + 1 < password.size()) ? 2 : 1;
		QString ch = password.mid(i, n);
		int w = fm.horizontalAdvance(ch);
		if (x + w > r.left() + room) {
			break;
		}
		QChar shown = password.at(i);
		p.setPen(n == 2 ? typeColor(HwKey::CHAR_SYMBOL) : characterColor(shown));
		p.drawText(QRect(x, r.top(), w + 1, r.height()), Qt::AlignLeft | Qt::AlignVCenter, ch);
		x += w;
		i += n - 1;
		HwKey::wipe(ch);
	}
	if (cut) {
		p.setPen(Theme::colors().textSoft);
		p.drawText(QRect(x, r.top(), fm.horizontalAdvance(ellipsis) + 1, r.height()), Qt::AlignLeft | Qt::AlignVCenter,
			   ellipsis);
		x += fm.horizontalAdvance(ellipsis);
	}
	return x - r.left();
}

int barHeight()
{
	return Theme::px(5);
}

int lineHeight()
{
	return Theme::px(18);
}

int chipHeight()
{
	return Theme::px(24);
}

int gap()
{
	return Theme::px(9);
}

void paintBar(QPainter &p, const QRectF &r, const Summary &s)
{
	const Theme::Palette &c = Theme::colors();
	QColor fill = ratingColor(s);
	qreal g = Theme::px(4);
	qreal w = (r.width() - 3 * g) / 4.0;
	qreal radius = r.height() / 2.0;
	p.save();
	p.setRenderHint(QPainter::Antialiasing);
	p.setPen(Qt::NoPen);
	for (int i = 0; i < 4; i++) {
		QRectF part(r.left() + i * (w + g), r.top(), w, r.height());
		p.setBrush(c.midlight);
		p.drawRoundedRect(part, radius, radius);
		double share = s.empty ? 0 : (s.bits - STEPS[i]) / (STEPS[i + 1] - STEPS[i]);
		share = qBound(0.0, share, 1.0);
		if (share > 0) {
			QRectF done = part;
			done.setWidth(qMax(part.height(), part.width() * share));
			p.setBrush(fill);
			p.drawRoundedRect(done, radius, radius);
		}
	}
	p.restore();
}

int paintRating(QPainter &p, const QRect &r, const Summary &s, bool rightAlignLength)
{
	const Theme::Palette &c = Theme::colors();
	QFont labelFont = Theme::font(13, QFont::DemiBold);
	QFont bitsFont = Theme::font(13, QFont::Medium);
	QFont lengthFont = Theme::font(13);
	int x = r.left();
	int space = Theme::px(8);
	p.setFont(labelFont);
	p.setPen(ratingColor(s));
	int w = QFontMetrics(labelFont).horizontalAdvance(s.label);
	p.drawText(QRect(x, r.top(), w + 1, r.height()), Qt::AlignLeft | Qt::AlignVCenter, s.label);
	x += w;
	QString bits = bitsText(s);
	if (!bits.isEmpty()) {
		x += space;
		p.setFont(bitsFont);
		p.setPen(c.text);
		w = QFontMetrics(bitsFont).horizontalAdvance(bits);
		p.drawText(QRect(x, r.top(), w + 1, r.height()), Qt::AlignLeft | Qt::AlignVCenter, bits);
		x += w;
	}
	QString length = lengthText(s);
	if (!length.isEmpty()) {
		p.setFont(lengthFont);
		p.setPen(c.textSoft);
		w = QFontMetrics(lengthFont).horizontalAdvance(length);
		int left = rightAlignLength ? qMax(x + space, r.right() + 1 - w) : x + space;
		p.drawText(QRect(left, r.top(), w + 1, r.height()), Qt::AlignLeft | Qt::AlignVCenter, length);
		x = left + w;
	}
	return x - r.left();
}

int layoutChips(int width, const Summary &s, QVector<QRect> *rects)
{
	rects->clear();
	int x = 0, y = 0;
	int g = Theme::px(CHIP_GAP);
	for (int t = 0; t < 4; t++) {
		int w = chipWidth(t, s.counts.count[t]);
		if (x > 0 && x + w > width) {
			x = 0;
			y += chipHeight() + g;
		}
		rects->append(QRect(x, y, w, chipHeight()));
		x += w + g;
	}
	return y + chipHeight();
}

void paintChips(QPainter &p, const QPoint &origin, const QVector<QRect> &rects, const Summary &s)
{
	const Theme::Palette &c = Theme::colors();
	QFont glyphFont = chipGlyphFont();
	QFont countFont = Theme::font(CHIP_FONT, QFont::DemiBold);
	QFontMetrics gm(glyphFont);
	p.save();
	p.setRenderHint(QPainter::Antialiasing);
	for (int t = 0; t < rects.size() && t < 4; t++) {
		QRectF r = QRectF(rects.at(t).translated(origin)).adjusted(0.5, 0.5, -0.5, -0.5);
		bool has = s.counts.count[t] > 0;
		p.setPen(QPen(has ? c.buttonBorder : c.line, 1));
		p.setBrush(has ? c.tag : QColor(Qt::transparent));
		p.drawRoundedRect(r, Theme::px(7), Theme::px(7));
		int x = int(r.left()) + Theme::px(CHIP_PAD);
		p.setFont(glyphFont);
		p.setPen(has ? typeColor(t) : c.textFaint);
		int gw = gm.horizontalAdvance(GLYPHS[t]);
		p.drawText(QRect(x, int(r.top()), gw + 1, int(r.height())), Qt::AlignLeft | Qt::AlignVCenter, GLYPHS[t]);
		x += gw + Theme::px(CHIP_INNER_GAP);
		p.setFont(countFont);
		p.setPen(has ? c.text : c.textFaint);
		p.drawText(QRect(x, int(r.top()), int(r.right()) - x, int(r.height())), Qt::AlignLeft | Qt::AlignVCenter,
			   QString::number(s.counts.count[t]));
	}
	p.restore();
}

QString chipTip(int type, const Summary &s)
{
	int n = s.counts.count[type];
	return QString(NAMES[type]) + ": " + (n ? QString::number(n) : QString("none"));
}

} // namespace Strength

using namespace Strength;

StrengthIndicator::StrengthIndicator(Kind kind, QWidget *parent) :
	QWidget(parent),
	m_kind(kind),
	m_corner(nullptr)
{
	QSizePolicy policy(QSizePolicy::Preferred, QSizePolicy::Fixed);
	policy.setHeightForWidth(true);
	setSizePolicy(policy);
	setAccessibleName("Password strength");
	setPassword(QString());
	connect(Theme::Notifier::get(), &Theme::Notifier::changed, this, [this]() { update(); });
}

void StrengthIndicator::setPassword(const QString &password)
{
	m_summary = summarize(password, m_kind == MasterPassword);
	setAccessibleDescription(spokenText(m_summary));
	if (QAccessible::isActive()) {
		QAccessibleEvent event(this, QAccessible::DescriptionChanged);
		QAccessible::updateAccessibility(&event);
	}
	updateGeometry();
	update();
}

void StrengthIndicator::setCornerWidget(QWidget *widget)
{
	m_corner = widget;
	widget->setParent(this);
	widget->show();
	placeCorner();
	updateGeometry();
}

int StrengthIndicator::chipsWidth(int width) const
{
	if (m_corner) {
		width -= m_corner->sizeHint().width() + Theme::px(12);
	}
	return qMax(Theme::px(60), width);
}

int StrengthIndicator::adviceHeight(int width) const
{
	if (m_kind != MasterPassword) {
		return 0;
	}
	int lines = 2;
	if (!m_summary.advice.isEmpty() && width > 0) {
		QFontMetrics fm(Theme::font(12));
		QRect r = fm.boundingRect(QRect(0, 0, width, 1000), Qt::TextWordWrap, m_summary.advice);
		lines = qMax(lines, (r.height() + Theme::px(16) - 1) / Theme::px(16));
	}
	return gap() + lines * Theme::px(16);
}

int StrengthIndicator::chipsTop() const
{
	return Theme::px(3) + barHeight() + gap() + lineHeight() + gap();
}

bool StrengthIndicator::hasHeightForWidth() const
{
	return true;
}

int StrengthIndicator::heightForWidth(int width) const
{
	QVector<QRect> rects;
	int chips = layoutChips(chipsWidth(width), m_summary, &rects);
	if (m_corner) {
		chips = qMax(chips, m_corner->sizeHint().height());
	}
	return chipsTop() + chips + adviceHeight(width);
}

QSize StrengthIndicator::sizeHint() const
{
	int w = Theme::px(360);
	return QSize(w, heightForWidth(w));
}

QSize StrengthIndicator::minimumSizeHint() const
{
	int w = Theme::px(200);
	return QSize(w, heightForWidth(w));
}

void StrengthIndicator::paintEvent(QPaintEvent *)
{
	QPainter p(this);
	int w = width();
	int y = Theme::px(3);
	paintBar(p, QRectF(0, y, w, barHeight()), m_summary);
	y += barHeight() + gap();
	paintRating(p, QRect(0, y, w, lineHeight()), m_summary);
	y += lineHeight() + gap();
	QVector<QRect> rects;
	int chips = layoutChips(chipsWidth(w), m_summary, &rects);
	int rowH = m_corner ? qMax(chips, m_corner->sizeHint().height()) : chips;
	paintChips(p, QPoint(0, y + (rowH - chips) / 2), rects, m_summary);
	y += rowH;
	if (m_kind == MasterPassword && !m_summary.advice.isEmpty()) {
		y += gap();
		p.setFont(Theme::font(12));
		p.setPen(Theme::colors().textSoft);
		p.drawText(QRect(0, y, w, height() - y), Qt::TextWordWrap | Qt::AlignLeft | Qt::AlignTop, m_summary.advice);
	}
}

void StrengthIndicator::placeCorner()
{
	if (!m_corner) {
		return;
	}
	QSize s = m_corner->sizeHint();
	QVector<QRect> rects;
	int chips = layoutChips(chipsWidth(width()), m_summary, &rects);
	int rowH = qMax(chips, s.height());
	m_corner->setGeometry(width() - s.width(), chipsTop() + (rowH - s.height()) / 2, s.width(), s.height());
}

void StrengthIndicator::resizeEvent(QResizeEvent *event)
{
	QWidget::resizeEvent(event);
	placeCorner();
}

bool StrengthIndicator::event(QEvent *event)
{
	if (event->type() == QEvent::ToolTip) {
		QHelpEvent *help = static_cast<QHelpEvent *>(event);
		QVector<QRect> rects;
		int chips = layoutChips(chipsWidth(width()), m_summary, &rects);
		int rowH = m_corner ? qMax(chips, m_corner->sizeHint().height()) : chips;
		QPoint origin(0, chipsTop() + (rowH - chips) / 2);
		for (int t = 0; t < rects.size(); t++) {
			QRect r = rects.at(t).translated(origin);
			if (r.contains(help->pos())) {
				QToolTip::showText(help->globalPos(), chipTip(t, m_summary), this, r);
				return true;
			}
		}
		QToolTip::hideText();
		event->ignore();
		return true;
	}
	return QWidget::event(event);
}

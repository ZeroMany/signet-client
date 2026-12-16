#include "toastcard.h"
#include "theme.h"
#include "themebutton.h"

#include <QPainter>

//
// ToastCard
//

ToastCard::ToastCard(QWidget *parent) :
	QWidget(parent),
	m_icon(Check)
{
	setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
	m_clearButton = new ThemeButton("Clear now", ThemeButton::Outline, this);
	m_clearButton->setMetrics(34, 10, 13, 12);
	m_clearButton->setToolTip("Clear the clipboard now");
	connect(m_clearButton, SIGNAL(clicked()), this, SIGNAL(clearNow()));
	m_closeButton = new ThemeButton(QString(), ThemeButton::Plain, this);
	m_closeButton->setIconName("close");
	m_closeButton->setMetrics(34, 10, 13, 9);
	m_closeButton->setToolTip("Dismiss");
	m_closeButton->setAccessibleName("Dismiss");
	connect(m_closeButton, SIGNAL(clicked()), this, SLOT(dismiss()));
	m_hideTimer.setSingleShot(true);
	connect(&m_hideTimer, SIGNAL(timeout()), this, SLOT(dismiss()));
	hide();
}

QSize ToastCard::sizeHint() const
{
	return QSize(Theme::px(640), Theme::px(60));
}

QSize ToastCard::minimumSizeHint() const
{
	return QSize(Theme::px(320), Theme::px(60));
}

void ToastCard::showNote(Icon icon, const QString &title, const QString &text, bool canClear, int hideAfterMs)
{
	m_icon = icon;
	m_title = title;
	m_text = text;
	m_clearButton->setVisible(canClear);
	if (hideAfterMs > 0) {
		m_hideTimer.start(hideAfterMs);
	} else {
		m_hideTimer.stop();
	}
	placeButtons();
	show();
	update();
}

void ToastCard::setText(const QString &text)
{
	m_text = text;
	update();
}

void ToastCard::dismiss()
{
	m_hideTimer.stop();
	if (isVisible()) {
		hide();
		emit dismissed();
	}
}

void ToastCard::resizeEvent(QResizeEvent *event)
{
	QWidget::resizeEvent(event);
	placeButtons();
}

void ToastCard::placeButtons()
{
	QSize cs = m_closeButton->sizeHint();
	int x = width() - Theme::px(12) - cs.width();
	m_closeButton->setGeometry(x, (height() - cs.height()) / 2, cs.width(), cs.height());
	if (m_clearButton->isVisibleTo(this)) {
		QSize s = m_clearButton->sizeHint();
		x -= Theme::px(14) + s.width();
		m_clearButton->setGeometry(x, (height() - s.height()) / 2, s.width(), s.height());
	}
}

void ToastCard::paintEvent(QPaintEvent *event)
{
	Q_UNUSED(event);
	const Theme::Palette &c = Theme::colors();
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	p.setPen(QPen(c.cardBorder, 1));
	p.setBrush(c.card);
	p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), Theme::px(16), Theme::px(16));

	QColor iconBg, iconFg;
	QString iconName;
	switch (m_icon) {
	case Check:
		iconBg = Theme::mix(c.success, c.card, 0.18);
		iconFg = c.success;
		iconName = "check";
		break;
	case Typed:
		iconBg = Theme::mix(Theme::accent(), c.card, 0.18);
		iconFg = Theme::accent();
		iconName = "keyboard";
		break;
	case Opened:
		iconBg = c.hover;
		iconFg = c.text;
		iconName = "open";
		break;
	}
	int circle = Theme::px(34);
	QRectF cr(Theme::px(16), (height() - circle) / 2.0, circle, circle);
	p.setPen(Qt::NoPen);
	p.setBrush(iconBg);
	p.drawEllipse(cr);
	int is = Theme::px(17);
	p.drawPixmap(QPointF(cr.center().x() - is / 2.0, cr.center().y() - is / 2.0), Theme::pixmap(iconName, iconFg, 17));

	int x = cr.right() + Theme::px(14);
	int right = (m_clearButton->isVisible() ? m_clearButton->geometry().left() : m_closeButton->geometry().left()) - Theme::px(14);
	int w = qMax(0, right - x);
	QFont tf = Theme::font(14, QFont::DemiBold);
	QFont df = Theme::font(13);
	QFontMetrics tm(tf), dm(df);
	int textH = tm.height() + Theme::px(2) + dm.height();
	int top = (height() - textH) / 2;
	p.setFont(tf);
	p.setPen(c.text);
	p.drawText(QRect(x, top, w, tm.height()), Qt::AlignLeft | Qt::AlignVCenter, tm.elidedText(m_title, Qt::ElideRight, w));
	p.setFont(df);
	p.setPen(c.textSoft);
	p.drawText(QRect(x, top + tm.height() + Theme::px(2), w, dm.height()), Qt::AlignLeft | Qt::AlignVCenter,
		   dm.elidedText(m_text, Qt::ElideRight, w));
}

//
// ShortcutBar
//

ShortcutBar::ShortcutBar(QWidget *parent) :
	QWidget(parent)
{
	setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
}

void ShortcutBar::setItems(const QList<QPair<QString, QString> > &items)
{
	m_items = items;
	updateGeometry();
	update();
}

int ShortcutBar::itemWidth(const QPair<QString, QString> &item) const
{
	QFontMetrics fm(Theme::font(12));
	return Theme::keyHintWidth(item.first) + Theme::px(7) + fm.horizontalAdvance(item.second);
}

QSize ShortcutBar::sizeHint() const
{
	int w = Theme::px(16) * 2;
	for (int i = 0; i < m_items.size(); i++) {
		w += itemWidth(m_items.at(i));
		if (i) {
			w += Theme::px(18);
		}
	}
	return QSize(w, Theme::px(36));
}

QSize ShortcutBar::minimumSizeHint() const
{
	return sizeHint();
}

void ShortcutBar::paintEvent(QPaintEvent *event)
{
	Q_UNUSED(event);
	const Theme::Palette &c = Theme::colors();
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	p.setPen(QPen(c.line, 1));
	p.setBrush(QColor("#15181D"));
	p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), Theme::px(12), Theme::px(12));
	QFont f = Theme::font(12);
	QFontMetrics fm(f);
	int x = Theme::px(16);
	for (const auto &item : m_items) {
		int kw = Theme::drawKeyHint(&p, QRectF(x, 0, Theme::keyHintWidth(item.first), height()), item.first, c.buttonText);
		x += kw + Theme::px(7);
		p.setFont(f);
		p.setPen(c.textSoft);
		int tw = fm.horizontalAdvance(item.second);
		p.drawText(QRect(x, 0, tw + 1, height()), Qt::AlignLeft | Qt::AlignVCenter, item.second);
		x += tw + Theme::px(18);
	}
}

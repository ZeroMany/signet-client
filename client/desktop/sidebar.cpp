#include "sidebar.h"
#include "theme.h"
#include "themebutton.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollArea>
#include <QVBoxLayout>

//
// SidebarItem
//

SidebarItem::SidebarItem(const QString &key, const QString &label, const QString &iconName, Style style, QWidget *parent) :
	QAbstractButton(parent),
	m_key(key),
	m_iconName(iconName),
	m_style(style),
	m_count(-1),
	m_active(false),
	m_parentOfActive(false),
	m_hover(false)
{
	setText(label);
	setCursor(Qt::PointingHandCursor);
	setFocusPolicy(Qt::TabFocus);
	setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	setToolTip(label);
}

void SidebarItem::setCount(int count)
{
	m_count = count;
	update();
}

void SidebarItem::setActive(bool active)
{
	m_active = active;
	update();
}

void SidebarItem::setParentOfActive(bool on)
{
	m_parentOfActive = on;
	update();
}

QSize SidebarItem::sizeHint() const
{
	int h = 34;
	switch (m_style) {
	case Folder:
		h = 28;
		break;
	case Footer:
		h = 30;
		break;
	default:
		break;
	}
	return QSize(Theme::px(120), Theme::px(h));
}

void SidebarItem::enterEvent(QEnterEvent *event)
{
	m_hover = true;
	update();
	QAbstractButton::enterEvent(event);
}

void SidebarItem::leaveEvent(QEvent *event)
{
	m_hover = false;
	update();
	QAbstractButton::leaveEvent(event);
}

void SidebarItem::paintEvent(QPaintEvent *event)
{
	Q_UNUSED(event);
	const Theme::Palette &c = Theme::colors();
	QColor accent = Theme::accent();
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);

	int radius = (m_style == Folder) ? 9 : 10;
	QColor bg = Qt::transparent;
	if (m_active) {
		bg = Theme::mix(accent, c.sidebar, 0.15);
	} else if (m_hover || isDown()) {
		bg = c.sidebarHover;
	}
	if (bg.alpha()) {
		p.setPen(Qt::NoPen);
		p.setBrush(bg);
		p.drawRoundedRect(QRectF(rect()), Theme::px(radius), Theme::px(radius));
	}
	if (hasFocus()) {
		p.setPen(QPen(c.text, 2));
		p.setBrush(Qt::NoBrush);
		p.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), Theme::px(radius), Theme::px(radius));
	}

	int left = 10, iconSize = 18, gap = 12, fontPx = 14;
	QColor ink = c.buttonText;
	switch (m_style) {
	case Main:
		break;
	case Folder:
		left = 40;
		iconSize = 14;
		gap = 10;
		fontPx = 13;
		ink = c.textSoft;
		break;
	case Faint:
		fontPx = 13;
		ink = c.textSoft;
		break;
	case Footer:
		iconSize = 16;
		gap = 10;
		fontPx = 13;
		ink = c.textSoft;
		break;
	}
	bool strong = m_active || m_parentOfActive;
	if (strong) {
		ink = accent;
	} else if (m_hover && m_style != Main) {
		ink = c.text;
	}

	int x = Theme::px(left);
	if (!m_iconName.isEmpty()) {
		int s = Theme::px(iconSize);
		p.drawPixmap(QPointF(x, (height() - s) / 2.0), Theme::pixmap(m_iconName, ink, iconSize));
		x += s + Theme::px(gap);
	}
	int right = width() - Theme::px(10);
	if (m_count >= 0) {
		QFont cf = Theme::font(12);
		p.setFont(cf);
		p.setPen(c.textFaint);
		QString n = QString::number(m_count);
		int w = QFontMetrics(cf).horizontalAdvance(n);
		p.drawText(QRect(right - w, 0, w, height()), Qt::AlignRight | Qt::AlignVCenter, n);
		right -= w + Theme::px(10);
	}
	QFont f = Theme::font(fontPx, strong ? QFont::DemiBold : QFont::Medium);
	p.setFont(f);
	p.setPen(ink);
	QFontMetrics fm(f);
	int w = qMax(0, right - x);
	p.drawText(QRect(x, 0, w, height()), Qt::AlignLeft | Qt::AlignVCenter, fm.elidedText(text(), Qt::ElideRight, w));
}

//
// The small parts of the sidebar
//

namespace {

// "VAULT", "MANAGE"
class SidebarHeading : public QWidget
{
public:
	SidebarHeading(const QString &text, QWidget *parent = nullptr) :
		QWidget(parent),
		m_text(text.toUpper())
	{
		QFont f = headingFont();
		setFixedHeight(QFontMetrics(f).height() + Theme::px(6));
		setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	}
protected:
	void paintEvent(QPaintEvent *) override
	{
		QPainter p(this);
		p.setFont(headingFont());
		p.setPen(Theme::colors().textFaint);
		p.drawText(QRect(Theme::px(10), 0, width() - Theme::px(20), height() - Theme::px(6)),
			   Qt::AlignLeft | Qt::AlignVCenter, m_text);
	}
private:
	QString m_text;
	static QFont headingFont()
	{
		QFont f = Theme::font(11, QFont::DemiBold);
		f.setLetterSpacing(QFont::PercentageSpacing, 108);
		return f;
	}
};

// The app's icon and name at the top.
class BrandRow : public QWidget
{
public:
	BrandRow(QWidget *parent = nullptr) : QWidget(parent)
	{
		setFixedHeight(Theme::px(32));
		setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	}
protected:
	void paintEvent(QPaintEvent *) override
	{
		QPainter p(this);
		int s = Theme::px(28);
		int x = Theme::px(8);
		p.drawPixmap(QPointF(x, (height() - s) / 2.0), Theme::brandPixmap(28));
		x += s + Theme::px(10);
		QFont f = Theme::font(17, QFont::Bold);
		p.setFont(f);
		p.setPen(Theme::colors().text);
		p.drawText(QRect(x, 0, width() - x, height()), Qt::AlignLeft | Qt::AlignVCenter, "Signet Vibe");
	}
};

}

// The Signet: its name, that it is unlocked, Lock now and Lock and exit.
class DeviceCard : public QWidget
{
public:
	ThemeButton *lockButton;
	ThemeButton *exitButton;
	QString name;
	DeviceCard(QWidget *parent = nullptr) :
		QWidget(parent),
		name("Signet")
	{
		setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
		QVBoxLayout *l = new QVBoxLayout(this);
		int pad = Theme::px(14);
		l->setContentsMargins(pad, pad + Theme::px(40) + Theme::px(10), pad, pad);
		l->setSpacing(Theme::px(10));
		lockButton = new ThemeButton("Lock now", ThemeButton::Soft);
		lockButton->setIconName("lock");
		lockButton->setHint(Theme::keyText(QKeySequence(Qt::CTRL | Qt::Key_L)));
		lockButton->setMetrics(34, 10, 13, 12);
		lockButton->setStretchContents(true);
		lockButton->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
		lockButton->setToolTip("Lock the Signet. The app stays open.");
		exitButton = new ThemeButton("Lock and exit", ThemeButton::Outline);
		exitButton->setIconName("power");
		exitButton->setHint(Theme::keyText(QKeySequence(Qt::CTRL | Qt::Key_Q)));
		exitButton->setMetrics(34, 10, 13, 12);
		exitButton->setStretchContents(true);
		exitButton->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
		exitButton->setToolTip("Locks the Signet, then closes the app completely, tray icon included");
		l->addWidget(lockButton);
		l->addWidget(exitButton);
	}
protected:
	void paintEvent(QPaintEvent *) override
	{
		const Theme::Palette &c = Theme::colors();
		QPainter p(this);
		p.setRenderHint(QPainter::Antialiasing);
		p.setPen(QPen(c.panelBorder, 1));
		p.setBrush(c.field);
		p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), Theme::px(14), Theme::px(14));

		int pad = Theme::px(14);
		int tile = Theme::px(40);
		QRectF tileRect(pad, pad, tile, tile);
		p.setPen(Qt::NoPen);
		p.setBrush(c.softFill);
		p.drawRoundedRect(tileRect, Theme::px(10), Theme::px(10));
		int icon = Theme::px(22);
		p.drawPixmap(QPointF(tileRect.center().x() - icon / 2.0, tileRect.center().y() - icon / 2.0),
			     Theme::pixmap("device", c.text, 22));

		int x = pad + tile + Theme::px(12);
		int w = width() - x - pad;
		QFont nameFont = Theme::font(14, QFont::DemiBold);
		QFont stateFont = Theme::font(12);
		QFontMetrics nm(nameFont), sm(stateFont);
		int textH = nm.height() + Theme::px(2) + sm.height();
		int top = pad + (tile - textH) / 2;
		p.setFont(nameFont);
		p.setPen(c.text);
		p.drawText(QRect(x, top, w, nm.height()), Qt::AlignLeft | Qt::AlignVCenter, nm.elidedText(name, Qt::ElideRight, w));
		int y = top + nm.height() + Theme::px(2);
		qreal dot = Theme::px(7);
		p.setPen(Qt::NoPen);
		p.setBrush(c.success);
		p.drawEllipse(QRectF(x, y + (sm.height() - dot) / 2.0, dot, dot));
		p.setFont(stateFont);
		p.setPen(c.success);
		p.drawText(QRect(x + dot + Theme::px(6), y, w, sm.height()), Qt::AlignLeft | Qt::AlignVCenter, "Unlocked");
	}
};

//
// Sidebar
//

Sidebar::Sidebar(QWidget *parent) :
	QWidget(parent)
{
	const Theme::Palette &c = Theme::colors();
	QPalette pal = palette();
	pal.setColor(QPalette::Window, c.sidebar);
	setPalette(pal);
	setAutoFillBackground(true);

	QScrollArea *scroll = new QScrollArea();
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setWidgetResizable(true);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	scroll->viewport()->setAutoFillBackground(false);
	scroll->setAutoFillBackground(false);

	QWidget *content = new QWidget();
	content->setAutoFillBackground(false);
	QVBoxLayout *l = new QVBoxLayout(content);
	l->setContentsMargins(Theme::px(14), Theme::px(16), Theme::px(14), Theme::px(12));
	l->setSpacing(Theme::px(16));

	l->addWidget(new BrandRow());

	m_deviceCard = new DeviceCard();
	connect(m_deviceCard->lockButton, SIGNAL(clicked()), this, SIGNAL(lockNow()));
	connect(m_deviceCard->exitButton, SIGNAL(clicked()), this, SIGNAL(lockAndExit()));
	l->addWidget(m_deviceCard);

	m_vault = new QWidget();
	m_vaultLayout = new QVBoxLayout(m_vault);
	m_vaultLayout->setContentsMargins(0, 0, 0, 0);
	m_vaultLayout->setSpacing(Theme::px(2));
	m_vaultLayout->addWidget(new SidebarHeading("Vault"));
	l->addWidget(m_vault);

	QWidget *manage = new QWidget();
	QVBoxLayout *ml = new QVBoxLayout(manage);
	ml->setContentsMargins(0, 0, 0, 0);
	ml->setSpacing(Theme::px(2));
	ml->addWidget(new SidebarHeading("Manage"));
	addItem(ml, Item("device", "Device and backups", "device"));
	addItem(ml, Item("settings", "Settings", "settings"));
	l->addWidget(manage);

	l->addStretch(1);

	QVBoxLayout *fl = new QVBoxLayout();
	fl->setContentsMargins(0, 0, 0, 0);
	addItem(fl, Item("about", "About Signet Vibe", "info", -1, SidebarItem::Footer));
	l->addLayout(fl);

	scroll->setWidget(content);
	QVBoxLayout *outer = new QVBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);
	outer->addWidget(scroll);
}

SidebarItem *Sidebar::addItem(QVBoxLayout *layout, const Item &item)
{
	SidebarItem *w = new SidebarItem(item.key, item.label, item.icon, item.style);
	w->setCount(item.count);
	connect(w, SIGNAL(clicked()), this, SLOT(itemClicked()));
	layout->addWidget(w);
	m_items.append(w);
	return w;
}

void Sidebar::setDeviceName(const QString &name)
{
	m_deviceCard->name = name;
	m_deviceCard->update();
}

void Sidebar::setVaultItems(const QList<Item> &items)
{
	// Keep the keyboard focus on the same item if it is still there.
	QString focusKey;
	for (SidebarItem *w : m_vaultItems) {
		if (w->hasFocus()) {
			focusKey = w->key();
		}
		m_items.removeAll(w);
		m_vaultLayout->removeWidget(w);
		// Hidden now, because a popup that opens straight after this
		// runs its own event loop and the delete waits until it closes.
		w->hide();
		w->deleteLater();
	}
	m_vaultItems.clear();
	// Everything after the heading goes, spacing included.
	while (m_vaultLayout->count() > 1) {
		delete m_vaultLayout->takeAt(1);
	}
	for (int i = 0; i < items.size(); i++) {
		const Item &item = items.at(i);
		SidebarItem *w = addItem(m_vaultLayout, item);
		m_vaultItems.append(w);
		bool lastFolder = item.style == SidebarItem::Folder &&
				  (i + 1 == items.size() || items.at(i + 1).style != SidebarItem::Folder);
		if (lastFolder) {
			m_vaultLayout->addSpacing(Theme::px(4));
		}
		if (w->key() == focusKey) {
			w->setFocus();
		}
	}
	updateActive();
}

void Sidebar::setActive(const QString &key, const QString &parentKey)
{
	m_active = key;
	m_activeParent = parentKey;
	updateActive();
}

void Sidebar::updateActive()
{
	for (SidebarItem *w : m_items) {
		w->setActive(w->key() == m_active);
		w->setParentOfActive(!m_activeParent.isEmpty() && w->key() == m_activeParent);
	}
}

QRect Sidebar::itemGlobalRect(const QString &key) const
{
	for (SidebarItem *w : m_items) {
		if (w->key() == key) {
			return QRect(w->mapToGlobal(QPoint(0, 0)), w->size());
		}
	}
	return QRect(mapToGlobal(QPoint(0, 0)), QSize(width(), 0));
}

void Sidebar::itemClicked()
{
	SidebarItem *w = qobject_cast<SidebarItem *>(sender());
	if (w) {
		emit activated(w->key());
	}
}

//
// SidebarGrip
//

SidebarGrip::SidebarGrip(QWidget *parent) :
	QWidget(parent),
	m_dragging(false),
	m_hover(false),
	m_pressX(0)
{
	setCursor(Qt::SplitHCursor);
	setFocusPolicy(Qt::TabFocus);
	setToolTip("Drag to widen the sidebar. Double-click to reset it.");
	setAccessibleName("Sidebar width");
}

void SidebarGrip::paintEvent(QPaintEvent *event)
{
	Q_UNUSED(event);
	QPainter p(this);
	QColor color = Theme::colors().line;
	int w = 1;
	if (m_dragging || hasFocus()) {
		color = Theme::accent();
		w = 2;
	} else if (m_hover) {
		color = Theme::colors().handle;
	}
	p.fillRect(QRect((width() - w) / 2, 0, w, height()), color);
}

void SidebarGrip::mousePressEvent(QMouseEvent *event)
{
	if (event->button() == Qt::LeftButton) {
		m_dragging = true;
		m_pressX = event->globalPosition().toPoint().x();
		emit dragStarted();
		update();
	}
}

void SidebarGrip::mouseMoveEvent(QMouseEvent *event)
{
	if (m_dragging) {
		emit dragged(event->globalPosition().toPoint().x() - m_pressX);
	}
}

void SidebarGrip::mouseReleaseEvent(QMouseEvent *event)
{
	Q_UNUSED(event);
	m_dragging = false;
	update();
}

void SidebarGrip::mouseDoubleClickEvent(QMouseEvent *event)
{
	Q_UNUSED(event);
	emit reset();
}

void SidebarGrip::keyPressEvent(QKeyEvent *event)
{
	if (event->key() == Qt::Key_Left) {
		emit stepped(-1);
	} else if (event->key() == Qt::Key_Right) {
		emit stepped(1);
	} else {
		QWidget::keyPressEvent(event);
	}
}

void SidebarGrip::enterEvent(QEnterEvent *event)
{
	m_hover = true;
	update();
	QWidget::enterEvent(event);
}

void SidebarGrip::leaveEvent(QEvent *event)
{
	m_hover = false;
	update();
	QWidget::leaveEvent(event);
}

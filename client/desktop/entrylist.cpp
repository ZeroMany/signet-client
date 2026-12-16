#include "entrylist.h"
#include "theme.h"

#include "esdb.h"
#include "account.h"

#include <QHelpEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>
#include <QToolTip>
#include <QUrl>

// Sizes from the design, in design pixels.
static const int padTop = 4;
static const int padSide = 8;
static const int padBottom = 8;
static const int rowGap = 4;
static const int headerHeight = 31;
static const int entryHeight = 58;
static const int buttonHeight = 36;
// The compact list: shorter rows, smaller tiles and buttons.
static const int compactEntryHeight = 46;
static const int compactButtonHeight = 30;
static const int compactRowGap = 2;
static const int buttonGap = 8;

EntryList::EntryList(QWidget *parent) :
	QAbstractScrollArea(parent),
	m_totalHeight(0),
	m_showFolder(false),
	m_compact(false),
	m_genericIconKey(0),
	m_selected(nullptr),
	m_stateEntry(nullptr),
	m_stateAction(NoAction),
	m_state(Idle),
	m_waitLeft(1),
	m_revealEntry(nullptr),
	m_menuEntry(nullptr)
{
	setFrameShape(QFrame::NoFrame);
	setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	setFocusPolicy(Qt::NoFocus);
	viewport()->setMouseTracking(true);
	viewport()->setAutoFillBackground(false);
	setAutoFillBackground(false);
	verticalScrollBar()->setSingleStep(Theme::px(40));
}

bool EntryList::canCopyUsername(esdbEntry *entry)
{
	if (!entry || entry->type != ESDB_TYPE_ACCOUNT) {
		return false;
	}
	return !static_cast<account *>(entry)->userName.isEmpty();
}

QString EntryList::siteOf(const QString &url)
{
	QString text = url.trimmed();
	if (text.isEmpty()) {
		return QString();
	}
	QUrl u = QUrl::fromUserInput(text);
	QString host = u.host();
	if (host.isEmpty()) {
		return text;
	}
	if (host.startsWith("www.")) {
		host = host.mid(4);
	}
	return host;
}

void EntryList::setRows(const QList<Row> &rows)
{
	m_rows = rows;
	m_hover = Hit();
	m_pressed = Hit();
	relayout();
	if (m_selected && !containsEntry(m_selected)) {
		m_selected = nullptr;
		emit selectionChanged(nullptr);
	}
	viewport()->update();
}

void EntryList::setShowFolder(bool show)
{
	m_showFolder = show;
	viewport()->update();
}

void EntryList::setCompact(bool compact)
{
	if (m_compact == compact) {
		return;
	}
	m_compact = compact;
	relayout();
	if (m_selected) {
		ensureVisible(rowOf(m_selected));
	}
	setHover(Hit());
	viewport()->update();
}

void EntryList::setEmptyMessage(const QString &title, const QString &detail, const QString &buttonText)
{
	m_emptyTitle = title;
	m_emptyDetail = detail;
	m_emptyButton = buttonText;
	viewport()->update();
}

bool EntryList::containsEntry(esdbEntry *entry) const
{
	return rowOf(entry) >= 0;
}

int EntryList::rowOf(esdbEntry *entry) const
{
	if (!entry) {
		return -1;
	}
	for (int i = 0; i < m_rows.size(); i++) {
		if (!m_rows.at(i).header && m_rows.at(i).entry == entry) {
			return i;
		}
	}
	return -1;
}

void EntryList::setSelectedEntry(esdbEntry *entry)
{
	if (entry && !containsEntry(entry)) {
		entry = nullptr;
	}
	if (entry == m_selected) {
		return;
	}
	m_selected = entry;
	if (entry) {
		ensureVisible(rowOf(entry));
	}
	viewport()->update();
	emit selectionChanged(entry);
}

void EntryList::moveSelection(int step)
{
	int n = m_rows.size();
	if (!n) {
		return;
	}
	int row = rowOf(m_selected);
	int dir = step > 0 ? 1 : -1;
	int count = qAbs(step);
	if (row < 0) {
		row = dir > 0 ? -1 : n;
	}
	int found = row;
	int i = row;
	while (count > 0) {
		i += dir;
		if (i < 0 || i >= n) {
			break;
		}
		if (!m_rows.at(i).header) {
			found = i;
			count--;
		}
	}
	if (found >= 0 && found < n && found != row) {
		setSelectedEntry(m_rows.at(found).entry);
	}
}

void EntryList::selectFirst()
{
	for (const Row &r : m_rows) {
		if (!r.header) {
			setSelectedEntry(r.entry);
			verticalScrollBar()->setValue(0);
			return;
		}
	}
	setSelectedEntry(nullptr);
}

void EntryList::setActionState(esdbEntry *entry, Action action, State state)
{
	m_stateEntry = entry;
	m_stateAction = entry ? action : NoAction;
	m_state = entry ? state : Idle;
	if (state == Waiting) {
		m_waitLeft = 1;
	}
	viewport()->update();
}

void EntryList::setWaitLeft(qreal part)
{
	m_waitLeft = qBound(0.0, part, 1.0);
	viewport()->update();
}

void EntryList::setRevealed(esdbEntry *entry, const QString &text)
{
	m_revealEntry = text.isEmpty() ? nullptr : entry;
	m_revealText = text;
	viewport()->update();
}

void EntryList::setMenuOpenFor(esdbEntry *entry)
{
	m_menuEntry = entry;
	viewport()->update();
}

void EntryList::relayout()
{
	m_tops.clear();
	int y = Theme::px(padTop);
	int gap = Theme::px(rowGapPx());
	for (int i = 0; i < m_rows.size(); i++) {
		m_tops.append(y);
		y += rowHeight(i) + gap;
	}
	if (!m_rows.isEmpty()) {
		y -= gap;
	}
	m_totalHeight = y + Theme::px(padBottom);
	QScrollBar *bar = verticalScrollBar();
	bar->setRange(0, qMax(0, m_totalHeight - viewport()->height()));
	bar->setPageStep(viewport()->height());
}

int EntryList::rowGapPx() const
{
	return m_compact ? compactRowGap : rowGap;
}

int EntryList::buttonHeightPx() const
{
	return m_compact ? compactButtonHeight : buttonHeight;
}

int EntryList::tilePx() const
{
	return m_compact ? 30 : 38;
}

int EntryList::rowHeight(int row) const
{
	if (m_rows.at(row).header) {
		return Theme::px(headerHeight);
	}
	return Theme::px(m_compact ? compactEntryHeight : entryHeight);
}

QRect EntryList::rowRect(int row) const
{
	int side = Theme::px(padSide);
	return QRect(side, m_tops.at(row) - verticalScrollBar()->value(),
		     viewport()->width() - side * 2, rowHeight(row));
}

void EntryList::ensureVisible(int row)
{
	if (row < 0 || row >= m_tops.size()) {
		return;
	}
	QScrollBar *bar = verticalScrollBar();
	int top = m_tops.at(row);
	// Keep the heading above the first row of a group in view too.
	if (row > 0 && m_rows.at(row - 1).header) {
		top = m_tops.at(row - 1);
	}
	top -= Theme::px(padTop);
	int bottom = m_tops.at(row) + rowHeight(row) + Theme::px(padBottom);
	if (top < bar->value()) {
		bar->setValue(top);
	} else if (bottom > bar->value() + viewport()->height()) {
		bar->setValue(bottom - viewport()->height());
	}
}

QList<EntryList::Action> EntryList::actionsFor(esdbEntry *entry) const
{
	QList<Action> list;
	switch (entry->type) {
	case ESDB_TYPE_ACCOUNT:
		list << CopyUsername << CopyPassword << TypeLogin;
		break;
	case ESDB_TYPE_BOOKMARK:
		list << OpenWebsite;
		break;
	default:
		list << Open;
		break;
	}
	list << More;
	return list;
}

QString EntryList::actionText(esdbEntry *entry, Action action) const
{
	bool mine = (entry == m_stateEntry && action == m_stateAction);
	if (mine && m_state == Waiting) {
		return "Press button";
	}
	if (mine && m_state == Done) {
		return "Copied";
	}
	switch (action) {
	case CopyUsername:
		return "Copy username";
	case CopyPassword:
		return "Copy password";
	case OpenWebsite:
		return "Open website";
	case Open:
		return "Open";
	default:
		return QString();
	}
}

QString EntryList::actionIcon(esdbEntry *entry, Action action) const
{
	bool mine = (entry == m_stateEntry && action == m_stateAction);
	if (mine && m_state == Done) {
		return "check";
	}
	switch (action) {
	case CopyUsername:
		return "user";
	case CopyPassword:
		return "copy";
	case TypeLogin:
		return "keyboard";
	case OpenWebsite:
		return "open";
	case Open:
		return "eye";
	case More:
		return "more";
	default:
		return QString();
	}
}

QSize EntryList::actionSize(esdbEntry *entry, Action action) const
{
	Q_UNUSED(entry);
	int h = Theme::px(buttonHeightPx());
	if (action == TypeLogin || action == More) {
		return QSize(h, h);
	}
	// Wide enough for every text the button can show, so the buttons
	// don't move when one says "Copied".
	QFontMetrics fm(Theme::font(13, QFont::DemiBold));
	QStringList texts;
	switch (action) {
	case CopyUsername:
		texts << "Copy username" << "Copied";
		break;
	case CopyPassword:
		texts << "Copy password" << "Press button" << "Copied";
		break;
	case OpenWebsite:
		texts << "Open website";
		break;
	case Open:
		texts << "Open" << "Press button";
		break;
	default:
		break;
	}
	int textW = 0;
	for (const QString &t : texts) {
		textW = qMax(textW, fm.horizontalAdvance(t));
	}
	return QSize(Theme::px(13) * 2 + Theme::px(16) + Theme::px(7) + textW + 2, h);
}

QList<QPair<EntryList::Action, QRect> > EntryList::actionRects(int row) const
{
	QList<QPair<Action, QRect> > list;
	const Row &r = m_rows.at(row);
	if (r.header || !r.entry) {
		return list;
	}
	QRect rr = rowRect(row);
	int x = rr.right() + 1 - Theme::px(10);
	QList<Action> actions = actionsFor(r.entry);
	for (int i = actions.size() - 1; i >= 0; i--) {
		QSize s = actionSize(r.entry, actions.at(i));
		QRect b(x - s.width(), rr.top() + (rr.height() - s.height()) / 2, s.width(), s.height());
		list.prepend(qMakePair(actions.at(i), b));
		x = b.left() - Theme::px(buttonGap);
	}
	return list;
}

QRect EntryList::emptyButtonRect() const
{
	if (!m_rows.isEmpty() || m_emptyButton.isEmpty()) {
		return QRect();
	}
	QFontMetrics tm(Theme::font(15, QFont::DemiBold));
	QFontMetrics dm(Theme::font(13));
	int y = Theme::px(48) + Theme::px(28) + Theme::px(10) + tm.height() + Theme::px(10) + dm.height() + Theme::px(16);
	QFontMetrics bm(Theme::font(13, QFont::Medium));
	int w = bm.horizontalAdvance(m_emptyButton) + Theme::px(28);
	return QRect((viewport()->width() - w) / 2, y, w, Theme::px(36));
}

EntryList::Hit EntryList::hitAt(const QPoint &pos) const
{
	Hit hit;
	if (m_rows.isEmpty()) {
		hit.emptyButton = emptyButtonRect().contains(pos);
		return hit;
	}
	for (int i = 0; i < m_rows.size(); i++) {
		QRect r = rowRect(i);
		if (r.bottom() < pos.y()) {
			continue;
		}
		if (r.top() > pos.y()) {
			break;
		}
		if (!r.contains(pos) || m_rows.at(i).header) {
			return hit;
		}
		hit.row = i;
		for (auto &b : actionRects(i)) {
			if (b.second.contains(pos)) {
				hit.action = b.first;
			}
		}
		return hit;
	}
	return hit;
}

void EntryList::setHover(const Hit &hit)
{
	if (hit.row == m_hover.row && hit.action == m_hover.action && hit.emptyButton == m_hover.emptyButton) {
		return;
	}
	m_hover = hit;
	bool pointing = hit.emptyButton || hit.row >= 0;
	if (hit.action == CopyUsername && hit.row >= 0 && !canCopyUsername(m_rows.at(hit.row).entry)) {
		pointing = false;
	}
	viewport()->setCursor(pointing ? Qt::PointingHandCursor : Qt::ArrowCursor);
	viewport()->update();
}

QRect EntryList::actionGlobalRect(esdbEntry *entry, Action action) const
{
	int row = rowOf(entry);
	if (row < 0) {
		return QRect();
	}
	for (auto &b : actionRects(row)) {
		if (b.first == action) {
			return QRect(viewport()->mapToGlobal(b.second.topLeft()), b.second.size());
		}
	}
	return rowGlobalRect(entry);
}

QRect EntryList::rowGlobalRect(esdbEntry *entry) const
{
	int row = rowOf(entry);
	if (row < 0) {
		return QRect(viewport()->mapToGlobal(QPoint(0, 0)), QSize(viewport()->width(), 0));
	}
	QRect r = rowRect(row);
	return QRect(viewport()->mapToGlobal(r.topLeft()), r.size());
}

//
// Painting
//

void EntryList::paintEvent(QPaintEvent *event)
{
	Q_UNUSED(event);
	QPainter p(viewport());
	p.setRenderHint(QPainter::Antialiasing);
	p.setRenderHint(QPainter::SmoothPixmapTransform);
	if (m_rows.isEmpty()) {
		paintEmpty(p);
		return;
	}
	int h = viewport()->height();
	for (int i = 0; i < m_rows.size(); i++) {
		QRect r = rowRect(i);
		if (r.bottom() < 0) {
			continue;
		}
		if (r.top() > h) {
			break;
		}
		if (m_rows.at(i).header) {
			paintHeader(p, i, r);
		} else {
			paintEntry(p, i, r);
		}
	}
}

void EntryList::paintHeader(QPainter &p, int row, const QRect &r)
{
	const Row &hr = m_rows.at(row);
	QColor ink = Theme::colors().textFaint;
	int x = r.left() + Theme::px(12);
	QRect textBox(x, r.top() + Theme::px(10), r.width() - Theme::px(24), r.height() - Theme::px(16));
	if (hr.pinHeader) {
		int s = Theme::px(14);
		p.drawPixmap(QPointF(x, textBox.center().y() - s / 2.0 + 0.5), Theme::pixmap("pin", ink, 14));
		textBox.setLeft(x + s + Theme::px(8));
	}
	QFont f = Theme::font(12, QFont::DemiBold);
	f.setLetterSpacing(QFont::PercentageSpacing, 106);
	p.setFont(f);
	p.setPen(ink);
	p.drawText(textBox, Qt::AlignLeft | Qt::AlignVCenter, hr.label.toUpper());
}

QColor EntryList::letterColor(const QString &title)
{
	static const char *colors[] = {
		"#7FB2FF", "#F28DB2", "#7DD37F", "#F4A261",
		"#A99BFF", "#5FD4C4", "#E3B65C", "#D59BF6"
	};
	uint h = qHash(title.toLower());
	return QColor(colors[h % 8]);
}

void EntryList::paintTile(QPainter &p, esdbEntry *entry, const QRect &tile)
{
	const Theme::Palette &c = Theme::colors();
	qreal radius = Theme::px(m_compact ? 8 : 10);
	QIcon icon = entry->getIcon();
	if (!icon.isNull() && icon.cacheKey() != m_genericIconKey) {
		p.setPen(Qt::NoPen);
		p.setBrush(c.iconTile);
		p.drawRoundedRect(QRectF(tile), radius, radius);
		if (c.iconTileBorder.alpha()) {
			p.setBrush(Qt::NoBrush);
			p.setPen(QPen(c.iconTileBorder, 1));
			p.drawRoundedRect(QRectF(tile).adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);
		}
		int s = Theme::px(m_compact ? 21 : 26);
		QPixmap pm = icon.pixmap(QSize(s, s));
		QSize ps = pm.size() / pm.devicePixelRatio();
		p.drawPixmap(QRect(tile.center().x() - ps.width() / 2 + 1, tile.center().y() - ps.height() / 2 + 1,
				   ps.width(), ps.height()), pm);
		return;
	}
	QString title = entry->getTitle().trimmed();
	QString letter;
	for (QChar ch : title) {
		if (ch.isLetterOrNumber()) {
			letter = ch.toUpper();
			break;
		}
	}
	if (letter.isEmpty()) {
		letter = "?";
	}
	p.setPen(Qt::NoPen);
	p.setBrush(letterColor(title));
	p.drawRoundedRect(QRectF(tile), radius, radius);
	p.setFont(Theme::font(m_compact ? 13 : 16, QFont::Bold));
	p.setPen(QColor("#0E1013"));
	p.drawText(tile, Qt::AlignCenter, letter);
}

QString EntryList::subText(esdbEntry *entry) const
{
	switch (entry->type) {
	case ESDB_TYPE_ACCOUNT: {
		account *a = static_cast<account *>(entry);
		QString user = a->userName.isEmpty() ? a->email : a->userName;
		QString site = siteOf(a->url);
		if (!user.isEmpty() && !site.isEmpty()) {
			return user + QString::fromUtf8(" \u00b7 ") + site;
		}
		return user.isEmpty() ? site : user;
	}
	case ESDB_TYPE_BOOKMARK:
		return siteOf(entry->getUrl());
	default:
		return QString();
	}
}

void EntryList::paintEntry(QPainter &p, int row, const QRect &r)
{
	const Theme::Palette &c = Theme::colors();
	QColor accent = Theme::accent();
	esdbEntry *entry = m_rows.at(row).entry;
	bool selected = (entry == m_selected);
	bool hover = (m_hover.row == row);

	if (selected || hover) {
		QColor bg = selected ? Theme::mix(accent, c.panel, Theme::isLight() ? 0.07 : 0.09) : c.rowHover;
		p.setPen(Qt::NoPen);
		p.setBrush(bg);
		p.drawRoundedRect(QRectF(r), Theme::px(12), Theme::px(12));
	}

	int tileSize = Theme::px(tilePx());
	QRect tile(r.left() + Theme::px(12), r.top() + (r.height() - tileSize) / 2, tileSize, tileSize);
	paintTile(p, entry, tile);

	QList<QPair<Action, QRect> > buttons = actionRects(row);
	for (auto &b : buttons) {
		paintButton(p, entry, b.first, b.second, selected, m_hover.row == row && m_hover.action == b.first);
	}

	int textLeft = tile.right() + 1 + Theme::px(12);
	int textRight = (buttons.isEmpty() ? r.right() : buttons.first().second.left()) - Theme::px(10);
	int textW = qMax(0, textRight - textLeft);

	QFont nameFont = Theme::font(m_compact ? 14 : 15, QFont::DemiBold);
	QFont subFont = Theme::font(m_compact ? 12 : 13);
	bool revealed = (entry == m_revealEntry && !m_revealText.isEmpty());
	QString sub = revealed ? m_revealText : subText(entry);
	if (revealed) {
		subFont.setFamily("monospace");
		subFont.setStyleHint(QFont::Monospace);
	}
	QFontMetrics nm(nameFont), sm(subFont);
	int nameH = Theme::px(m_compact ? 19 : 20);
	int subH = Theme::px(m_compact ? 16 : 18);
	int lineGap = Theme::px(m_compact ? 0 : 2);
	int blockH = sub.isEmpty() ? nameH : nameH + lineGap + subH;
	int top = r.top() + (r.height() - blockH) / 2;

	QString name = entry->getTitle();
	QString folder = m_showFolder ? entry->getPath() : QString();
	int gap = Theme::px(8);
	int nameW = qMin(nm.horizontalAdvance(name), textW);
	int tagW = 0;
	QFont tagFont = Theme::font(11, QFont::DemiBold);
	QFontMetrics tm(tagFont);
	if (!folder.isEmpty()) {
		int tagFull = tm.horizontalAdvance(folder) + Theme::px(14) + 2;
		if (nameW + gap + tagFull > textW) {
			nameW = qMin(nm.horizontalAdvance(name), qMax(int(textW * 0.7), textW - gap - tagFull));
		}
		tagW = qMin(tagFull, textW - nameW - gap);
		if (tagW < Theme::px(28)) {
			tagW = 0;
		}
	}
	p.setFont(nameFont);
	p.setPen(c.text);
	p.drawText(QRect(textLeft, top, nameW + 1, nameH), Qt::AlignLeft | Qt::AlignVCenter,
		   nm.elidedText(name, Qt::ElideRight, nameW + 1));
	if (tagW) {
		QRectF tag(textLeft + nameW + gap, top + (nameH - Theme::px(20)) / 2.0, tagW, Theme::px(20));
		p.setPen(Qt::NoPen);
		p.setBrush(c.tag);
		p.drawRoundedRect(tag, Theme::px(6), Theme::px(6));
		p.setFont(tagFont);
		p.setPen(c.textSoft);
		QRectF inner = tag.adjusted(Theme::px(7), 0, -Theme::px(7), 0);
		p.drawText(inner, Qt::AlignLeft | Qt::AlignVCenter,
			   tm.elidedText(folder, Qt::ElideRight, int(inner.width())));
	}
	if (!sub.isEmpty()) {
		p.setFont(subFont);
		p.setPen(revealed ? accent : c.textSoft);
		p.drawText(QRect(textLeft, top + nameH + lineGap, textW, subH), Qt::AlignLeft | Qt::AlignVCenter,
			   sm.elidedText(sub, Qt::ElideRight, textW));
	}
}

static void drawRing(QPainter &p, const QRectF &box, qreal part, const QColor &ink)
{
	qreal s = box.width() / 20.0;
	QRectF circle = box.adjusted(2 * s, 2 * s, -2 * s, -2 * s);
	p.setBrush(Qt::NoBrush);
	p.setPen(QPen(QColor(0, 0, 0, 56), 2.5 * s));
	p.drawEllipse(circle);
	QPen pen(ink, 2.5 * s);
	pen.setCapStyle(Qt::RoundCap);
	p.setPen(pen);
	p.drawArc(circle, 90 * 16, int(-360 * 16 * part));
}

void EntryList::paintButton(QPainter &p, esdbEntry *entry, Action action, const QRect &r, bool selected, bool hover)
{
	const Theme::Palette &c = Theme::colors();
	QColor accent = Theme::accent();
	bool mine = (entry == m_stateEntry && action == m_stateAction);
	State state = mine ? m_state : Idle;
	bool enabled = true;
	if (action == CopyUsername) {
		enabled = canCopyUsername(entry);
	} else if (action == OpenWebsite) {
		enabled = !entry->getUrl().trimmed().isEmpty();
	}

	QColor bg = Qt::transparent, fg = c.buttonText, bd = c.fieldBorder;
	if (action == More) {
		bd = Qt::transparent;
		if (hover || m_menuEntry == entry) {
			bg = c.hover;
		}
	} else if (state == Waiting) {
		bg = accent;
		fg = c.onAccent;
		bd = accent;
	} else if (state == Done) {
		QColor s = c.success;
		bg = Theme::mix(s, c.window, 0.16);
		fg = s;
		bd = Theme::mix(s, c.window, 0.40);
	} else if (!enabled) {
		fg = c.disabled;
		bd = c.line;
	} else if (selected && action == CopyPassword) {
		// Lighter in the light look, so the accent text keeps 4.5:1.
		bg = Theme::mix(accent, c.window, Theme::isLight() ? (hover ? 0.16 : 0.10) : (hover ? 0.24 : 0.16));
		fg = accent;
		bd = Theme::mix(accent, c.window, 0.40);
	} else if (selected || hover) {
		bg = hover ? c.hover : c.rowButton;
		fg = c.text;
		bd = c.rowButtonBorder;
	}

	qreal radius = (action == More) ? Theme::px(10) : r.height() / 2.0;
	p.setPen(bd.alpha() ? QPen(bd, 1) : Qt::NoPen);
	p.setBrush(bg);
	p.drawRoundedRect(QRectF(r).adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);

	QString text = (action == TypeLogin || action == More) ? QString() : actionText(entry, action);
	int iconPx = (action == More) ? 18 : (action == TypeLogin ? 17 : 16);
	int is = Theme::px(iconPx);
	QFont f = Theme::font(13, QFont::DemiBold);
	QFontMetrics fm(f);
	int contentW = is + (text.isEmpty() ? 0 : Theme::px(7) + fm.horizontalAdvance(text));
	int x = r.left() + (r.width() - contentW) / 2;
	QRectF iconBox(x, r.top() + (r.height() - is) / 2.0, is, is);
	if (state == Waiting) {
		drawRing(p, iconBox, m_waitLeft, fg);
	} else {
		p.drawPixmap(iconBox.topLeft(), Theme::pixmap(actionIcon(entry, action), fg, iconPx));
	}
	if (!text.isEmpty()) {
		p.setFont(f);
		p.setPen(fg);
		p.drawText(QRect(x + is + Theme::px(7), r.top(), r.right() - x, r.height()), Qt::AlignLeft | Qt::AlignVCenter, text);
	}
}

void EntryList::paintEmpty(QPainter &p)
{
	const Theme::Palette &c = Theme::colors();
	if (m_emptyTitle.isEmpty()) {
		return;
	}
	int w = viewport()->width();
	int y = Theme::px(48);
	int is = Theme::px(28);
	p.drawPixmap(QPointF((w - is) / 2.0, y), Theme::pixmap("search", c.textSoft, 28));
	y += is + Theme::px(10);
	QFont tf = Theme::font(15, QFont::DemiBold);
	QFontMetrics tm(tf);
	p.setFont(tf);
	p.setPen(c.text);
	p.drawText(QRect(Theme::px(16), y, w - Theme::px(32), tm.height()), Qt::AlignHCenter | Qt::AlignVCenter,
		   tm.elidedText(m_emptyTitle, Qt::ElideMiddle, w - Theme::px(32)));
	y += tm.height() + Theme::px(10);
	QFont df = Theme::font(13);
	QFontMetrics dm(df);
	p.setFont(df);
	p.setPen(c.textSoft);
	p.drawText(QRect(Theme::px(16), y, w - Theme::px(32), dm.height()), Qt::AlignHCenter | Qt::AlignVCenter,
		   dm.elidedText(m_emptyDetail, Qt::ElideRight, w - Theme::px(32)));
	QRect b = emptyButtonRect();
	if (b.isValid()) {
		bool hover = m_hover.emptyButton;
		p.setPen(QPen(c.buttonBorder, 1));
		p.setBrush(hover ? c.hover : Qt::transparent);
		p.drawRoundedRect(QRectF(b).adjusted(0.5, 0.5, -0.5, -0.5), Theme::px(10), Theme::px(10));
		p.setFont(Theme::font(13, QFont::Medium));
		p.setPen(c.text);
		p.drawText(b, Qt::AlignCenter, m_emptyButton);
	}
}

//
// Mouse and scrolling
//

void EntryList::resizeEvent(QResizeEvent *event)
{
	QAbstractScrollArea::resizeEvent(event);
	relayout();
}

void EntryList::scrollContentsBy(int dx, int dy)
{
	Q_UNUSED(dx);
	Q_UNUSED(dy);
	setHover(hitAt(viewport()->mapFromGlobal(QCursor::pos())));
	viewport()->update();
}

void EntryList::mousePressEvent(QMouseEvent *event)
{
	if (event->button() != Qt::LeftButton) {
		return;
	}
	Hit hit = hitAt(event->pos());
	m_pressed = hit;
	if (hit.row >= 0) {
		setSelectedEntry(m_rows.at(hit.row).entry);
	}
}

void EntryList::mouseReleaseEvent(QMouseEvent *event)
{
	if (event->button() != Qt::LeftButton) {
		return;
	}
	Hit hit = hitAt(event->pos());
	Hit pressed = m_pressed;
	m_pressed = Hit();
	if (pressed.emptyButton && hit.emptyButton) {
		emit emptyButtonClicked();
		return;
	}
	if (pressed.row >= 0 && pressed.row == hit.row && pressed.action != NoAction && pressed.action == hit.action) {
		esdbEntry *entry = m_rows.at(hit.row).entry;
		if (hit.action == CopyUsername && !canCopyUsername(entry)) {
			return;
		}
		emit actionClicked(entry, hit.action);
	}
}

void EntryList::mouseMoveEvent(QMouseEvent *event)
{
	setHover(hitAt(event->pos()));
}

void EntryList::mouseDoubleClickEvent(QMouseEvent *event)
{
	Hit hit = hitAt(event->pos());
	// The second click of a double-click on a button does nothing, so a
	// quick double-click doesn't copy or type twice.
	if (hit.row >= 0 && hit.action == NoAction) {
		emit menuRequested(m_rows.at(hit.row).entry);
	}
}

void EntryList::contextMenuEvent(QContextMenuEvent *event)
{
	Hit hit = hitAt(event->pos());
	if (hit.row >= 0) {
		setSelectedEntry(m_rows.at(hit.row).entry);
		emit menuRequested(m_rows.at(hit.row).entry);
	}
}

void EntryList::leaveEvent(QEvent *event)
{
	setHover(Hit());
	QAbstractScrollArea::leaveEvent(event);
}

QString EntryList::tooltipFor(esdbEntry *entry, Action action) const
{
	switch (action) {
	case CopyUsername:
		if (!canCopyUsername(entry)) {
			return "This account has no username";
		}
		return "Copy the " + entry->getTitle() + " username (" + Theme::keyText(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_C)) +
		       "). No button press needed.";
	case CopyPassword:
		return "Copy the " + entry->getTitle() + " password (" + Theme::keyText(QKeySequence(Qt::CTRL | Qt::Key_C)) +
		       "). Needs a press of the Signet button.";
	case TypeLogin:
		return "Type login: the Signet types the username and password for you (" +
		       Theme::keyText(QKeySequence(Qt::CTRL | Qt::Key_T)) + ")";
	case OpenWebsite:
		return "Open " + siteOf(entry->getUrl()) + " in your web browser (" + Theme::keyText(QKeySequence(Qt::CTRL | Qt::Key_O)) + ")";
	case Open:
		return "Open " + entry->getTitle() + ". Needs a press of the Signet button.";
	case More:
		return "More actions for " + entry->getTitle();
	default:
		return QString();
	}
}

bool EntryList::viewportEvent(QEvent *event)
{
	switch (event->type()) {
	case QEvent::ToolTip: {
		QHelpEvent *help = static_cast<QHelpEvent *>(event);
		Hit hit = hitAt(help->pos());
		QString text;
		if (hit.row >= 0 && hit.action != NoAction) {
			text = tooltipFor(m_rows.at(hit.row).entry, hit.action);
		}
		if (text.isEmpty()) {
			QToolTip::hideText();
			event->ignore();
		} else {
			QToolTip::showText(help->globalPos(), text, viewport());
		}
		return true;
	}
	case QEvent::Leave:
		setHover(Hit());
		break;
	default:
		break;
	}
	return QAbstractScrollArea::viewportEvent(event);
}

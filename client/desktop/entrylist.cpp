#include "entrylist.h"
#include "theme.h"
#include "hwkey/loginkey.h"

#include "esdb.h"
#include "account.h"

#include <QAccessibleWidget>
#include <QHelpEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPointer>
#include <QScrollBar>
#include <QTimer>
#include <QToolTip>
#include <QUrl>
#include <QWindow>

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
// Rows moved by Page Up and Page Down.
static const int pageRows = 6;

static QAccessibleInterface *entryListAccessibleFactory(const QString &className, QObject *object);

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
	m_revealLeft(0),
	m_menuEntry(nullptr),
	m_focusAction(NoAction),
	m_accessibleEmptyButton(0)
{
	static bool factoryInstalled = false;
	if (!factoryInstalled) {
		QAccessible::installFactory(entryListAccessibleFactory);
		factoryInstalled = true;
	}
	setFrameShape(QFrame::NoFrame);
	setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	// Tab reaches the list, but a click leaves the focus in the search
	// box, so typing still searches.
	setFocusPolicy(Qt::TabFocus);
	viewport()->setMouseTracking(true);
	viewport()->setAutoFillBackground(false);
	setAutoFillBackground(false);
	verticalScrollBar()->setSingleStep(Theme::px(40));
}

EntryList::~EntryList()
{
	HwKey::wipe(m_revealPassword);
	dropAccessible(false);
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
	dropAccessible(true);
	if (m_selected && !containsEntry(m_selected)) {
		m_selected = nullptr;
		m_focusAction = NoAction;
		emit selectionChanged(nullptr);
	}
	viewport()->update();
	if (QAccessible::isActive()) {
		QAccessibleEvent event(this, QAccessible::ObjectReorder);
		QAccessible::updateAccessibility(&event);
		notifyAccessibleFocus();
	}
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
	// Keep the same button when moving up or down, if the row has it.
	if (!entry || !actionsFor(entry).contains(m_focusAction)) {
		m_focusAction = NoAction;
	}
	if (entry) {
		ensureVisible(rowOf(entry));
	}
	viewport()->update();
	emit selectionChanged(entry);
	if (entry && QAccessible::isActive()) {
		QAccessibleEvent event(accessibleRow(entry), QAccessible::Selection);
		QAccessible::updateAccessibility(&event);
		notifyAccessibleFocus();
	}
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
	esdbEntry *oldEntry = m_stateEntry;
	Action oldAction = m_stateAction;
	m_stateEntry = entry;
	m_stateAction = entry ? action : NoAction;
	m_state = entry ? state : Idle;
	if (state == Waiting) {
		m_waitLeft = 1;
	}
	viewport()->update();
	// A screen reader hears "Copy password, press the button on your
	// Signet", then "copied".
	notifyAccessibleName(oldEntry, oldAction);
	if (entry != oldEntry || m_stateAction != oldAction) {
		notifyAccessibleName(entry, m_stateAction);
	}
}

void EntryList::setWaitLeft(qreal part)
{
	m_waitLeft = qBound(0.0, part, 1.0);
	viewport()->update();
}

void EntryList::setRevealed(esdbEntry *entry, const QString &password, int secondsLeft)
{
	esdbEntry *was = m_revealEntry;
	if (password.isEmpty()) {
		entry = nullptr;
	}
	if (entry != was || password != m_revealPassword) {
		HwKey::wipe(m_revealPassword);
		m_revealPassword = password;
		m_revealStrength = Strength::summarize(password, false);
	}
	m_revealEntry = entry;
	m_revealLeft = secondsLeft;
	if (entry != was) {
		// The row grows for the strength, or shrinks back.
		relayout();
		if (entry) {
			ensureVisible(rowOf(entry));
		}
	}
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

int EntryList::entryHeightPx() const
{
	return Theme::px(m_compact ? compactEntryHeight : entryHeight);
}

// The parts of a row that's showing its password, in design pixels.
static const int revealPad = 10;
static int revealNameHeight(bool compact)
{
	return compact ? 19 : 20;
}
static int revealPasswordHeight(bool compact)
{
	return compact ? 20 : 22;
}

int EntryList::rowHeight(int row) const
{
	const Row &r = m_rows.at(row);
	if (r.header) {
		return Theme::px(headerHeight);
	}
	if (r.entry && r.entry == m_revealEntry) {
		QVector<QRect> chips;
		// The password goes beside the buttons if there's room, else
		// under them. The strength is always under them, so it can use
		// the whole width.
		int top = revealPasswordBelow(row) ? entryHeightPx()
			  : Theme::px(revealPad) + Theme::px(revealNameHeight(m_compact)) + Theme::px(2);
		int h = top + Theme::px(revealPasswordHeight(m_compact)) + Strength::gap() + Strength::lineHeight() +
			Strength::gap() + Strength::layoutChips(revealWidth(), m_revealStrength, &chips) +
			Theme::px(revealPad);
		return qMax(entryHeightPx(), h);
	}
	return entryHeightPx();
}

int EntryList::revealWidth() const
{
	int side = Theme::px(padSide);
	return qMax(0, viewport()->width() - side * 2 - Theme::px(12) - Theme::px(tilePx()) - Theme::px(12) * 2);
}

bool EntryList::revealPasswordBelow(int row) const
{
	return textWidth(row) < Theme::px(220);
}

int EntryList::textWidth(int row) const
{
	const Row &r = m_rows.at(row);
	int side = Theme::px(padSide);
	int left = side + Theme::px(12) + Theme::px(tilePx()) + Theme::px(12);
	int right = viewport()->width() - side - Theme::px(10);
	if (r.entry) {
		QList<Action> actions = actionsFor(r.entry);
		for (int i = 0; i < actions.size(); i++) {
			right -= actionSize(r.entry, actions.at(i)).width() + (i ? Theme::px(buttonGap) : 0);
		}
		if (!actions.isEmpty()) {
			right -= Theme::px(10);
		}
	}
	return qMax(0, right - left);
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
		// A row that grew for a shown password keeps its buttons at the top.
		QRect b(x - s.width(), rr.top() + (entryHeightPx() - s.height()) / 2, s.width(), s.height());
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
	if (selected && hasFocus() && m_focusAction == NoAction) {
		qreal w = Theme::px(2);
		p.setPen(QPen(accent, w));
		p.setBrush(Qt::NoBrush);
		p.drawRoundedRect(QRectF(r).adjusted(w / 2, w / 2, -w / 2, -w / 2), Theme::px(12) - w / 2, Theme::px(12) - w / 2);
	}

	int tileSize = Theme::px(tilePx());
	QRect tile(r.left() + Theme::px(12), r.top() + (entryHeightPx() - tileSize) / 2, tileSize, tileSize);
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
	bool revealed = (entry == m_revealEntry && !m_revealPassword.isEmpty());
	QString sub = revealed ? QString() : subText(entry);
	QFontMetrics nm(nameFont), sm(subFont);
	int nameH = Theme::px(m_compact ? 19 : 20);
	int subH = Theme::px(m_compact ? 16 : 18);
	int lineGap = Theme::px(m_compact ? 0 : 2);
	int blockH = sub.isEmpty() ? nameH : nameH + lineGap + subH;
	int top = r.top() + (r.height() - blockH) / 2;
	if (revealed) {
		nameH = Theme::px(revealNameHeight(m_compact));
		lineGap = Theme::px(2);
		top = r.top() + Theme::px(revealPad);
	}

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
		p.setPen(c.textSoft);
		p.drawText(QRect(textLeft, top + nameH + lineGap, textW, subH), Qt::AlignLeft | Qt::AlignVCenter,
			   sm.elidedText(sub, Qt::ElideRight, textW));
	}
	if (revealed) {
		bool below = revealPasswordBelow(row);
		int pwTop = below ? r.top() + entryHeightPx() : top + nameH + lineGap;
		paintRevealed(p, QRect(textLeft, pwTop, below ? revealWidth() : textW, Theme::px(revealPasswordHeight(m_compact))),
			      revealWidth());
	}
}

// Under the name of a row that's showing its password: the password, each
// character colored by kind, and "hides in N s"; then the strength bar
// with its rating, and the chips for the kinds of character.
void EntryList::paintRevealed(QPainter &p, const QRect &passwordArea, int width)
{
	const Theme::Palette &c = Theme::colors();
	const QRect &area = passwordArea;
	int y = area.top();
	int pwH = Theme::px(revealPasswordHeight(m_compact));
	QFont hidesFont = Theme::font(13);
	QString hides = QString("hides in %1 s").arg(m_revealLeft);
	int hidesW = QFontMetrics(hidesFont).horizontalAdvance(hides);
	int space = Theme::px(14);
	int pwRoom = qMax(0, area.width() - hidesW - space);
	int used = Strength::paintPassword(p, QRect(area.left(), y, pwRoom, pwH), m_revealPassword,
					   Strength::passwordFont(m_compact ? 14 : 15));
	p.setFont(hidesFont);
	p.setPen(c.textSoft);
	p.drawText(QRect(area.left() + used + space, y, hidesW + 1, pwH), Qt::AlignLeft | Qt::AlignVCenter, hides);
	y += pwH + Strength::gap();

	// The strength, under the buttons: the whole width.
	QRect strength(area.left(), y, width, 0);
	int lineH = Strength::lineHeight();
	int barW = qMin(Theme::px(132), strength.width());
	p.save();
	p.setClipRect(QRect(area.left(), y, strength.width(), lineH));
	Strength::paintBar(p, QRectF(area.left(), y + (lineH - Strength::barHeight()) / 2.0, barW, Strength::barHeight()),
			   m_revealStrength);
	int ratingLeft = area.left() + barW + Theme::px(12);
	Strength::paintRating(p, QRect(ratingLeft, y, qMax(0, area.left() + strength.width() - ratingLeft), lineH), m_revealStrength,
			      false);
	p.restore();
	y += lineH + Strength::gap();

	QVector<QRect> chips;
	Strength::layoutChips(strength.width(), m_revealStrength, &chips);
	Strength::paintChips(p, QPoint(area.left(), y), chips, m_revealStrength);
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
	bool enabled = actionEnabled(entry, action);

	QColor bg = Qt::transparent, fg = c.buttonText, bd = c.fieldBorder;
	if (action == More) {
		bd = Qt::transparent;
		if (hover || m_menuEntry == entry) {
			bg = c.hover;
		}
	} else if (state == Waiting) {
		bg = Theme::accentFill();
		fg = Theme::onAccentFill();
		bd = bg;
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
	if (selected && hasFocus() && action == m_focusAction) {
		// The keyboard focus: a ring just outside the button.
		qreal w = Theme::px(2);
		qreal out = Theme::px(2) + w / 2;
		p.setPen(QPen(accent, w));
		p.setBrush(Qt::NoBrush);
		p.drawRoundedRect(QRectF(r).adjusted(-out, -out, out, out), radius + out, radius + out);
	}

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
		if (hasFocus()) {
			qreal w = Theme::px(2);
			qreal out = Theme::px(2) + w / 2;
			p.setPen(QPen(Theme::accent(), w));
			p.setBrush(Qt::NoBrush);
			p.drawRoundedRect(QRectF(b).adjusted(-out, -out, out, out), Theme::px(10) + out, Theme::px(10) + out);
		}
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
		pressAction(m_rows.at(hit.row).entry, hit.action);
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
	if (event->reason() == QContextMenuEvent::Keyboard) {
		if (m_selected) {
			emit menuRequested(m_selected);
		}
		return;
	}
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

//
// Keyboard
//

bool EntryList::actionEnabled(esdbEntry *entry, Action action) const
{
	if (!entry) {
		return false;
	}
	if (action == CopyUsername) {
		return canCopyUsername(entry);
	}
	if (action == OpenWebsite) {
		return !entry->getUrl().trimmed().isEmpty();
	}
	return action != NoAction;
}

void EntryList::pressAction(esdbEntry *entry, Action action)
{
	if (!actionEnabled(entry, action)) {
		return;
	}
	emit actionClicked(entry, action);
}

void EntryList::setFocusAction(Action action)
{
	if (action == m_focusAction) {
		return;
	}
	m_focusAction = action;
	viewport()->update();
	notifyAccessibleFocus();
}

void EntryList::moveFocusAction(int step)
{
	if (!m_selected) {
		return;
	}
	QList<Action> actions = actionsFor(m_selected);
	// -1 is the row itself, left of its first button.
	int i = actions.indexOf(m_focusAction) + step;
	i = qBound(-1, i, actions.size() - 1);
	setFocusAction(i < 0 ? NoAction : actions.at(i));
}

void EntryList::keyPressEvent(QKeyEvent *event)
{
	Qt::KeyboardModifiers mods = event->modifiers() & ~Qt::KeypadModifier;
	int key = event->key();
	if (m_rows.isEmpty()) {
		if ((key == Qt::Key_Return || key == Qt::Key_Enter || key == Qt::Key_Space) && emptyButtonRect().isValid()) {
			emit emptyButtonClicked();
			return;
		}
	}
	switch (key) {
	case Qt::Key_Down:
		moveSelection(1);
		return;
	case Qt::Key_Up:
		moveSelection(-1);
		return;
	case Qt::Key_PageDown:
		moveSelection(pageRows);
		return;
	case Qt::Key_PageUp:
		moveSelection(-pageRows);
		return;
	case Qt::Key_Home:
		selectFirst();
		return;
	case Qt::Key_End:
		moveSelection(m_rows.size());
		return;
	case Qt::Key_Right:
		moveFocusAction(1);
		return;
	case Qt::Key_Left:
		moveFocusAction(-1);
		return;
	case Qt::Key_Return:
	case Qt::Key_Enter:
	case Qt::Key_Space:
		if (m_selected) {
			if (m_focusAction != NoAction) {
				pressAction(m_selected, m_focusAction);
			} else {
				emit menuRequested(m_selected);
			}
		}
		return;
	case Qt::Key_Menu:
		if (m_selected) {
			emit menuRequested(m_selected);
		}
		return;
	case Qt::Key_F10:
		if (mods == Qt::ShiftModifier) {
			if (m_selected) {
				emit menuRequested(m_selected);
			}
			return;
		}
		break;
	case Qt::Key_Escape:
		if (m_focusAction != NoAction) {
			setFocusAction(NoAction);
		} else {
			emit backToSearch();
		}
		return;
	case Qt::Key_Backspace:
		emit typedForSearch(event);
		return;
	default:
		break;
	}
	QString text = event->text();
	if (!text.isEmpty() && text.at(0).isPrint() &&
	    !(mods & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))) {
		emit typedForSearch(event);
		return;
	}
	QAbstractScrollArea::keyPressEvent(event);
}

void EntryList::focusInEvent(QFocusEvent *event)
{
	QAbstractScrollArea::focusInEvent(event);
	if (!m_selected) {
		selectFirst();
	} else {
		ensureVisible(rowOf(m_selected));
	}
	viewport()->update();
	// After Qt tells screen readers that the list has the focus, say
	// which row has it.
	QTimer::singleShot(0, this, [this]() {
		notifyAccessibleFocus();
	});
}

void EntryList::focusOutEvent(QFocusEvent *event)
{
	QAbstractScrollArea::focusOutEvent(event);
	viewport()->update();
}

//
// Screen readers
//
// The list paints its rows itself, so it also describes them: the list
// has a list item for each entry (headings are left out; the folder and
// "pinned" are in each item's description), and each item has a button
// for each of the row's buttons. A shown password is never put in the
// description: only the screen shows it.
//

class EntryButtonAccessible : public QAccessibleInterface, public QAccessibleActionInterface
{
public:
	// With no entry, this is the button of the empty list ("New account").
	EntryButtonAccessible(EntryList *list, esdbEntry *entry, EntryList::Action action) :
		m_list(list), m_entry(entry), m_action(action)
	{
	}
	bool isValid() const override
	{
		if (!m_list) {
			return false;
		}
		if (!m_entry) {
			return m_list->m_rows.isEmpty() && !m_list->m_emptyButton.isEmpty();
		}
		return m_list->rowOf(m_entry) >= 0 && m_list->actionsFor(m_entry).contains(m_action);
	}
	QObject *object() const override
	{
		return nullptr;
	}
	QWindow *window() const override
	{
		return m_list ? m_list->window()->windowHandle() : nullptr;
	}
	QAccessibleInterface *parent() const override
	{
		if (!m_list) {
			return nullptr;
		}
		if (!m_entry) {
			return QAccessible::queryAccessibleInterface(m_list);
		}
		return m_list->accessibleRow(m_entry);
	}
	QAccessibleInterface *child(int) const override
	{
		return nullptr;
	}
	int childCount() const override
	{
		return 0;
	}
	int indexOfChild(const QAccessibleInterface *) const override
	{
		return -1;
	}
	QAccessibleInterface *childAt(int, int) const override
	{
		return nullptr;
	}
	QString text(QAccessible::Text t) const override
	{
		if (!isValid()) {
			return QString();
		}
		if (!m_entry) {
			return t == QAccessible::Name ? m_list->m_emptyButton : QString();
		}
		switch (t) {
		case QAccessible::Name:
			return m_list->accessibleButtonName(m_entry, m_action);
		case QAccessible::Description:
			return m_list->tooltipFor(m_entry, m_action);
		default:
			return QString();
		}
	}
	void setText(QAccessible::Text, const QString &) override
	{
	}
	QRect rect() const override
	{
		if (!isValid()) {
			return QRect();
		}
		if (!m_entry) {
			QRect b = m_list->emptyButtonRect();
			return QRect(m_list->viewport()->mapToGlobal(b.topLeft()), b.size());
		}
		return m_list->actionGlobalRect(m_entry, m_action);
	}
	QAccessible::Role role() const override
	{
		return QAccessible::Button;
	}
	QAccessible::State state() const override
	{
		QAccessible::State s;
		if (!isValid()) {
			s.invalid = true;
			return s;
		}
		s.focusable = true;
		if (!m_entry) {
			s.focused = m_list->hasFocus();
			return s;
		}
		s.disabled = !m_list->actionEnabled(m_entry, m_action);
		s.focused = m_list->hasFocus() && m_list->m_selected == m_entry && m_list->m_focusAction == m_action;
		s.hasPopup = (m_action == EntryList::More);
		QRect r = m_list->rowRect(m_list->rowOf(m_entry));
		s.offscreen = !m_list->viewport()->rect().intersects(r);
		return s;
	}
	void *interface_cast(QAccessible::InterfaceType t) override
	{
		if (t == QAccessible::ActionInterface) {
			return static_cast<QAccessibleActionInterface *>(this);
		}
		return nullptr;
	}
	QStringList actionNames() const override
	{
		return QStringList() << pressAction();
	}
	void doAction(const QString &name) override
	{
		if (!isValid() || name != pressAction()) {
			return;
		}
		if (!m_entry) {
			emit m_list->emptyButtonClicked();
			return;
		}
		m_list->setSelectedEntry(m_entry);
		m_list->pressAction(m_entry, m_action);
	}
	QStringList keyBindingsForAction(const QString &) const override
	{
		return QStringList();
	}
	esdbEntry *entry() const
	{
		return m_entry;
	}
	EntryList::Action action() const
	{
		return m_action;
	}
private:
	QPointer<EntryList> m_list;
	esdbEntry *m_entry;
	EntryList::Action m_action;
};

class EntryRowAccessible : public QAccessibleInterface, public QAccessibleActionInterface
{
public:
	EntryRowAccessible(EntryList *list, esdbEntry *entry) : m_list(list), m_entry(entry)
	{
	}
	bool isValid() const override
	{
		return m_list && m_list->rowOf(m_entry) >= 0;
	}
	QObject *object() const override
	{
		return nullptr;
	}
	QWindow *window() const override
	{
		return m_list ? m_list->window()->windowHandle() : nullptr;
	}
	QAccessibleInterface *parent() const override
	{
		return m_list ? QAccessible::queryAccessibleInterface(m_list) : nullptr;
	}
	QAccessibleInterface *child(int index) const override
	{
		if (!isValid()) {
			return nullptr;
		}
		QList<EntryList::Action> actions = m_list->actionsFor(m_entry);
		if (index < 0 || index >= actions.size()) {
			return nullptr;
		}
		return m_list->accessibleButton(m_entry, actions.at(index));
	}
	int childCount() const override
	{
		return isValid() ? m_list->actionsFor(m_entry).size() : 0;
	}
	int indexOfChild(const QAccessibleInterface *child) const override
	{
		const EntryButtonAccessible *b = dynamic_cast<const EntryButtonAccessible *>(child);
		if (!b || b->entry() != m_entry || !isValid()) {
			return -1;
		}
		return m_list->actionsFor(m_entry).indexOf(b->action());
	}
	QAccessibleInterface *childAt(int x, int y) const override
	{
		if (!isValid()) {
			return nullptr;
		}
		QPoint pos = m_list->viewport()->mapFromGlobal(QPoint(x, y));
		for (auto &b : m_list->actionRects(m_list->rowOf(m_entry))) {
			if (b.second.contains(pos)) {
				return m_list->accessibleButton(m_entry, b.first);
			}
		}
		return nullptr;
	}
	QString text(QAccessible::Text t) const override
	{
		if (!isValid()) {
			return QString();
		}
		switch (t) {
		case QAccessible::Name:
			return m_entry->getTitle();
		case QAccessible::Description:
			return m_list->accessibleRowText(m_list->rowOf(m_entry));
		default:
			return QString();
		}
	}
	void setText(QAccessible::Text, const QString &) override
	{
	}
	QRect rect() const override
	{
		return isValid() ? m_list->rowGlobalRect(m_entry) : QRect();
	}
	QAccessible::Role role() const override
	{
		return QAccessible::ListItem;
	}
	QAccessible::State state() const override
	{
		QAccessible::State s;
		if (!isValid()) {
			s.invalid = true;
			return s;
		}
		s.selectable = true;
		s.focusable = true;
		s.selected = (m_list->m_selected == m_entry);
		s.focused = s.selected && m_list->hasFocus() && m_list->m_focusAction == EntryList::NoAction;
		s.offscreen = !m_list->viewport()->rect().intersects(m_list->rowRect(m_list->rowOf(m_entry)));
		return s;
	}
	void *interface_cast(QAccessible::InterfaceType t) override
	{
		if (t == QAccessible::ActionInterface) {
			return static_cast<QAccessibleActionInterface *>(this);
		}
		return nullptr;
	}
	QStringList actionNames() const override
	{
		return QStringList() << pressAction() << showMenuAction();
	}
	void doAction(const QString &name) override
	{
		if (!isValid()) {
			return;
		}
		if (name == pressAction()) {
			m_list->setSelectedEntry(m_entry);
		} else if (name == showMenuAction()) {
			m_list->setSelectedEntry(m_entry);
			emit m_list->menuRequested(m_entry);
		}
	}
	QStringList keyBindingsForAction(const QString &) const override
	{
		return QStringList();
	}
	esdbEntry *entry() const
	{
		return m_entry;
	}
private:
	QPointer<EntryList> m_list;
	esdbEntry *m_entry;
};

class EntryListAccessible : public QAccessibleWidget
{
public:
	explicit EntryListAccessible(EntryList *list) : QAccessibleWidget(list, QAccessible::List)
	{
	}
	EntryList *list() const
	{
		return static_cast<EntryList *>(widget());
	}
	QString text(QAccessible::Text t) const override
	{
		QString text = QAccessibleWidget::text(t);
		if (t == QAccessible::Description && list()->m_rows.isEmpty() && !list()->m_emptyTitle.isEmpty()) {
			text = list()->m_emptyTitle + ". " + list()->m_emptyDetail;
		}
		return text;
	}
	int childCount() const override
	{
		EntryList *l = list();
		if (l->m_rows.isEmpty()) {
			return l->m_emptyButton.isEmpty() ? 0 : 1;
		}
		int n = 0;
		for (const EntryList::Row &r : l->m_rows) {
			if (!r.header) {
				n++;
			}
		}
		return n;
	}
	QAccessibleInterface *child(int index) const override
	{
		EntryList *l = list();
		if (l->m_rows.isEmpty()) {
			return (index == 0 && !l->m_emptyButton.isEmpty()) ? l->accessibleButton(nullptr, EntryList::NoAction) : nullptr;
		}
		int n = 0;
		for (const EntryList::Row &r : l->m_rows) {
			if (r.header) {
				continue;
			}
			if (n == index) {
				return l->accessibleRow(r.entry);
			}
			n++;
		}
		return nullptr;
	}
	int indexOfChild(const QAccessibleInterface *child) const override
	{
		EntryList *l = list();
		if (dynamic_cast<const EntryButtonAccessible *>(child)) {
			return (l->m_rows.isEmpty() && !l->m_emptyButton.isEmpty()) ? 0 : -1;
		}
		const EntryRowAccessible *row = dynamic_cast<const EntryRowAccessible *>(child);
		if (!row) {
			return -1;
		}
		int n = 0;
		for (const EntryList::Row &r : l->m_rows) {
			if (r.header) {
				continue;
			}
			if (r.entry == row->entry()) {
				return n;
			}
			n++;
		}
		return -1;
	}
	QAccessibleInterface *childAt(int x, int y) const override
	{
		EntryList *l = list();
		EntryList::Hit hit = l->hitAt(l->viewport()->mapFromGlobal(QPoint(x, y)));
		if (hit.emptyButton) {
			return l->accessibleButton(nullptr, EntryList::NoAction);
		}
		if (hit.row >= 0) {
			return l->accessibleRow(l->m_rows.at(hit.row).entry);
		}
		return nullptr;
	}
	QAccessibleInterface *focusChild() const override
	{
		return list()->accessibleFocus();
	}
};

static QAccessibleInterface *entryListAccessibleFactory(const QString &className, QObject *object)
{
	if (className == QLatin1String("EntryList") && object && object->isWidgetType()) {
		return new EntryListAccessible(static_cast<EntryList *>(object));
	}
	return nullptr;
}

QAccessibleInterface *EntryList::accessibleRow(esdbEntry *entry) const
{
	if (!entry || rowOf(entry) < 0) {
		return nullptr;
	}
	QAccessible::Id id = m_accessibleRows.value(entry, 0);
	if (!id) {
		id = QAccessible::registerAccessibleInterface(new EntryRowAccessible(const_cast<EntryList *>(this), entry));
		m_accessibleRows.insert(entry, id);
	}
	return QAccessible::accessibleInterface(id);
}

QAccessibleInterface *EntryList::accessibleButton(esdbEntry *entry, Action action) const
{
	if (!entry) {
		if (!m_rows.isEmpty() || m_emptyButton.isEmpty()) {
			return nullptr;
		}
		if (!m_accessibleEmptyButton) {
			m_accessibleEmptyButton = QAccessible::registerAccessibleInterface(
				new EntryButtonAccessible(const_cast<EntryList *>(this), nullptr, NoAction));
		}
		return QAccessible::accessibleInterface(m_accessibleEmptyButton);
	}
	if (rowOf(entry) < 0 || !actionsFor(entry).contains(action)) {
		return nullptr;
	}
	QPair<esdbEntry *, int> key(entry, int(action));
	QAccessible::Id id = m_accessibleButtons.value(key, 0);
	if (!id) {
		id = QAccessible::registerAccessibleInterface(new EntryButtonAccessible(const_cast<EntryList *>(this), entry, action));
		m_accessibleButtons.insert(key, id);
	}
	return QAccessible::accessibleInterface(id);
}

QAccessibleInterface *EntryList::accessibleFocus() const
{
	if (!hasFocus()) {
		return nullptr;
	}
	if (m_rows.isEmpty()) {
		return accessibleButton(nullptr, NoAction);
	}
	if (!m_selected) {
		return nullptr;
	}
	if (m_focusAction != NoAction) {
		return accessibleButton(m_selected, m_focusAction);
	}
	return accessibleRow(m_selected);
}

// Rows that are still in the list keep their stand-ins, so a screen
// reader doesn't lose its place while the search narrows the list.
void EntryList::dropAccessible(bool keepShown)
{
	for (auto it = m_accessibleButtons.begin(); it != m_accessibleButtons.end();) {
		if (keepShown && containsEntry(it.key().first)) {
			++it;
		} else {
			QAccessible::deleteAccessibleInterface(it.value());
			it = m_accessibleButtons.erase(it);
		}
	}
	for (auto it = m_accessibleRows.begin(); it != m_accessibleRows.end();) {
		if (keepShown && containsEntry(it.key())) {
			++it;
		} else {
			QAccessible::deleteAccessibleInterface(it.value());
			it = m_accessibleRows.erase(it);
		}
	}
	if (m_accessibleEmptyButton && !(keepShown && m_rows.isEmpty())) {
		QAccessible::deleteAccessibleInterface(m_accessibleEmptyButton);
		m_accessibleEmptyButton = 0;
	}
}

void EntryList::notifyAccessibleFocus()
{
	if (!QAccessible::isActive() || !hasFocus()) {
		return;
	}
	QAccessibleInterface *iface = accessibleFocus();
	if (iface) {
		QAccessibleEvent event(iface, QAccessible::Focus);
		QAccessible::updateAccessibility(&event);
	}
}

void EntryList::notifyAccessibleName(esdbEntry *entry, Action action)
{
	if (!QAccessible::isActive() || !entry || action == NoAction) {
		return;
	}
	QAccessibleInterface *iface = accessibleButton(entry, action);
	if (iface) {
		QAccessibleEvent event(iface, QAccessible::NameChanged);
		QAccessible::updateAccessibility(&event);
	}
}

QString EntryList::accessibleRowText(int row) const
{
	esdbEntry *entry = m_rows.at(row).entry;
	QStringList parts;
	if (entry->type == ESDB_TYPE_ACCOUNT) {
		account *a = static_cast<account *>(entry);
		QString user = a->userName.isEmpty() ? a->email : a->userName;
		if (!user.isEmpty()) {
			parts << user;
		}
		QString site = siteOf(a->url);
		if (!site.isEmpty()) {
			parts << site;
		}
	} else if (entry->type == ESDB_TYPE_BOOKMARK) {
		QString site = siteOf(entry->getUrl());
		if (!site.isEmpty()) {
			parts << site;
		}
	}
	QString folder = entry->getPath();
	if (!folder.isEmpty()) {
		parts << "in " + folder;
	}
	if (entry == m_revealEntry && !m_revealPassword.isEmpty()) {
		parts << "password shown, " + Strength::spokenText(m_revealStrength);
	}
	for (int i = row - 1; i >= 0; i--) {
		if (m_rows.at(i).header) {
			if (m_rows.at(i).pinHeader) {
				parts << "pinned";
			}
			break;
		}
	}
	return parts.join(", ");
}

QString EntryList::accessibleButtonName(esdbEntry *entry, Action action) const
{
	QString name;
	switch (action) {
	case CopyUsername:
		name = "Copy username";
		break;
	case CopyPassword:
		name = "Copy password";
		break;
	case TypeLogin:
		name = "Type login";
		break;
	case OpenWebsite:
		name = "Open website";
		break;
	case Open:
		name = "Open";
		break;
	case More:
		name = "More actions";
		break;
	default:
		break;
	}
	if (entry == m_stateEntry && action == m_stateAction) {
		if (m_state == Waiting) {
			name += ", press the button on your Signet";
		} else if (m_state == Done) {
			name += (action == TypeLogin) ? ", typed" : ((action == CopyUsername || action == CopyPassword) ? ", copied" : ", done");
		}
	}
	return name;
}

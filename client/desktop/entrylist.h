#ifndef ENTRYLIST_H
#define ENTRYLIST_H

#include <QAbstractScrollArea>
#include <QColor>
#include <QList>
#include <QString>

struct esdbEntry;

//
// The list of accounts (or bookmarks, or other entries) in the main
// area. Each row has its own buttons: Copy username, Copy password, Type
// login and ... for accounts.
//
class EntryList : public QAbstractScrollArea
{
	Q_OBJECT
public:
	enum Action {
		NoAction,
		CopyUsername,
		CopyPassword,
		TypeLogin,
		OpenWebsite,
		Open,
		More
	};
	// What a row button shows.
	enum State {
		Idle,
		Waiting,  // for the Signet button
		Done      // "Copied", for a moment
	};
	struct Row {
		bool header;
		bool pinHeader;
		QString label;     // header text
		esdbEntry *entry;
		Row() : header(false), pinHeader(false), entry(nullptr) {}
	};

	explicit EntryList(QWidget *parent = nullptr);

	void setRows(const QList<Row> &rows);
	// Show each entry's folder next to its name.
	void setShowFolder(bool show);
	// Shorter rows, from Settings > List spacing.
	void setCompact(bool compact);
	bool isCompact() const
	{
		return m_compact;
	}
	// Entries with this icon have no icon of their own: they get a letter.
	void setGenericIconKey(qint64 key)
	{
		m_genericIconKey = key;
	}
	// The message shown when there are no rows, with an optional button.
	void setEmptyMessage(const QString &title, const QString &detail, const QString &buttonText);

	esdbEntry *selectedEntry() const
	{
		return m_selected;
	}
	void setSelectedEntry(esdbEntry *entry);
	void moveSelection(int step);
	void selectFirst();
	bool containsEntry(esdbEntry *entry) const;

	// One row button at a time can be waiting or done.
	void setActionState(esdbEntry *entry, Action action, State state);
	// How much of the wait for the button is left (1 to 0), for the
	// ring on a waiting button.
	void setWaitLeft(qreal part);
	// Shows a password in place of the username, until cleared with an
	// empty text.
	void setRevealed(esdbEntry *entry, const QString &text);
	esdbEntry *revealedEntry() const
	{
		return m_revealEntry;
	}
	// The ... button whose menu is open stays highlighted.
	void setMenuOpenFor(esdbEntry *entry);

	// Where a row's button is on the screen.
	QRect actionGlobalRect(esdbEntry *entry, Action action) const;
	QRect rowGlobalRect(esdbEntry *entry) const;

	// Whether a row button can be used for this entry.
	static bool canCopyUsername(esdbEntry *entry);
	static QString siteOf(const QString &url);
	// The color of the letter tile for an entry with no icon of its own.
	static QColor letterColor(const QString &title);

signals:
	void actionClicked(esdbEntry *entry, int action);
	void selectionChanged(esdbEntry *entry);
	// Double-click or right-click: the ... menu.
	void menuRequested(esdbEntry *entry);
	void emptyButtonClicked();

protected:
	void paintEvent(QPaintEvent *event) override;
	void resizeEvent(QResizeEvent *event) override;
	void mousePressEvent(QMouseEvent *event) override;
	void mouseReleaseEvent(QMouseEvent *event) override;
	void mouseMoveEvent(QMouseEvent *event) override;
	void mouseDoubleClickEvent(QMouseEvent *event) override;
	void contextMenuEvent(QContextMenuEvent *event) override;
	void leaveEvent(QEvent *event) override;
	bool viewportEvent(QEvent *event) override;
	void scrollContentsBy(int dx, int dy) override;

private:
	struct Hit {
		int row;
		Action action;
		bool emptyButton;
		Hit() : row(-1), action(NoAction), emptyButton(false) {}
	};
	QList<Row> m_rows;
	QList<int> m_tops;
	int m_totalHeight;
	bool m_showFolder;
	bool m_compact;
	qint64 m_genericIconKey;
	esdbEntry *m_selected;
	QString m_emptyTitle;
	QString m_emptyDetail;
	QString m_emptyButton;

	esdbEntry *m_stateEntry;
	Action m_stateAction;
	State m_state;
	qreal m_waitLeft;
	esdbEntry *m_revealEntry;
	QString m_revealText;
	esdbEntry *m_menuEntry;

	Hit m_hover;
	Hit m_pressed;

	void relayout();
	// Sizes that depend on the list spacing, in design pixels.
	int rowGapPx() const;
	int buttonHeightPx() const;
	int tilePx() const;
	int rowHeight(int row) const;
	QRect rowRect(int row) const;  // in viewport coordinates
	int rowOf(esdbEntry *entry) const;
	QList<Action> actionsFor(esdbEntry *entry) const;
	QSize actionSize(esdbEntry *entry, Action action) const;
	QString actionText(esdbEntry *entry, Action action) const;
	QString actionIcon(esdbEntry *entry, Action action) const;
	QList<QPair<Action, QRect> > actionRects(int row) const;
	QRect emptyButtonRect() const;
	Hit hitAt(const QPoint &pos) const;
	void setHover(const Hit &hit);
	void ensureVisible(int row);
	void paintHeader(QPainter &p, int row, const QRect &r);
	void paintEntry(QPainter &p, int row, const QRect &r);
	void paintTile(QPainter &p, esdbEntry *entry, const QRect &tile);
	void paintButton(QPainter &p, esdbEntry *entry, Action action, const QRect &r, bool selected, bool hover);
	void paintEmpty(QPainter &p);
	QString subText(esdbEntry *entry) const;
	QString tooltipFor(esdbEntry *entry, Action action) const;
};

#endif // ENTRYLIST_H

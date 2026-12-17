#ifndef SIDEBAR_H
#define SIDEBAR_H

#include <QAbstractButton>
#include <QList>
#include <QString>
#include <QWidget>

class QVBoxLayout;
class ThemeButton;

//
// One place to go in the sidebar: Accounts, a folder, Bookmarks,
// Settings and so on.
//
class SidebarItem : public QAbstractButton
{
	Q_OBJECT
public:
	enum Style {
		Main,    // a page: Accounts, Bookmarks, Settings
		Folder,  // a folder under Accounts
		Faint,   // Entry types
		Footer   // About Signet
	};
	SidebarItem(const QString &key, const QString &label, const QString &iconName, Style style, QWidget *parent = nullptr);
	QString key() const
	{
		return m_key;
	}
	// -1 shows no count.
	void setCount(int count);
	// The page that is open.
	void setActive(bool active);
	// A folder of this page is open: the label is in the accent color.
	void setParentOfActive(bool on);
	QSize sizeHint() const override;
protected:
	void paintEvent(QPaintEvent *event) override;
	void enterEvent(QEnterEvent *event) override;
	void leaveEvent(QEvent *event) override;
private:
	QString m_key;
	QString m_iconName;
	Style m_style;
	int m_count;
	bool m_active;
	bool m_parentOfActive;
	bool m_hover;
};

//
// The left side of the main window: the Signet, Lock now and Lock and
// exit, and the pages.
//
class Sidebar : public QWidget
{
	Q_OBJECT
public:
	struct Item {
		QString key;
		QString label;
		QString icon;
		int count;
		SidebarItem::Style style;
		Item(const QString &key_ = QString(), const QString &label_ = QString(),
		     const QString &icon_ = QString(), int count_ = -1,
		     SidebarItem::Style style_ = SidebarItem::Main) :
			key(key_), label(label_), icon(icon_), count(count_), style(style_)
		{
		}
	};
	explicit Sidebar(QWidget *parent = nullptr);
	void setDeviceName(const QString &name);
	// The pages in the Vault part (Accounts, its folders, Bookmarks...).
	void setVaultItems(const QList<Item> &items);
	// parentKey is the page a folder belongs to, if key is a folder.
	void setActive(const QString &key, const QString &parentKey = QString());
	// Where an item is on the screen, to open a menu next to it.
	QRect itemGlobalRect(const QString &key) const;
signals:
	void activated(const QString &key);
	void lockNow();
	void lockAndExit();
private slots:
	void itemClicked();
private:
	QWidget *m_vault;
	QVBoxLayout *m_vaultLayout;
	QList<SidebarItem *> m_items;
	QList<SidebarItem *> m_vaultItems;
	class DeviceCard *m_deviceCard;
	QString m_active;
	QString m_activeParent;
	SidebarItem *addItem(QVBoxLayout *layout, const Item &item);
	void updateActive();
};

//
// The thin line between the sidebar and the main area. Dragging it
// changes the sidebar's width; a double-click puts it back.
//
class SidebarGrip : public QWidget
{
	Q_OBJECT
public:
	explicit SidebarGrip(QWidget *parent = nullptr);
signals:
	// How far the mouse moved since the button went down, in pixels.
	void dragged(int dx);
	void dragStarted();
	void reset();
	// Arrow keys: -1 narrower, 1 wider.
	void stepped(int direction);
protected:
	void paintEvent(QPaintEvent *event) override;
	void mousePressEvent(QMouseEvent *event) override;
	void mouseMoveEvent(QMouseEvent *event) override;
	void mouseReleaseEvent(QMouseEvent *event) override;
	void mouseDoubleClickEvent(QMouseEvent *event) override;
	void keyPressEvent(QKeyEvent *event) override;
	void enterEvent(QEnterEvent *event) override;
	void leaveEvent(QEvent *event) override;
private:
	bool m_dragging;
	bool m_hover;
	int m_pressX;
};

#endif // SIDEBAR_H

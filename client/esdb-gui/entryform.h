#ifndef ENTRYFORM_H
#define ENTRYFORM_H

#include <QAbstractButton>
#include <QIcon>
#include <QList>
#include <QPair>
#include <QScrollArea>
#include <QString>
#include <QStringList>
#include <QWidget>

class EntryIconProvider;
class QAction;
class QDialog;
class QKeyEvent;
class QMenu;
class QLabel;
class QLineEdit;
class ThemeButton;

//
// The parts the entry editors share (Edit account, Edit bookmark): the
// text boxes, the icon tile and title at the top, the scrolling form,
// and the footer with Cancel and Save.
//
namespace EntryForm {

// The text boxes: 44 high, rounded, on the field color.
void styleInput(QWidget *w, int fontPx = 15);
QLineEdit *makeInput(const QString &accessibleName, int height = 44);
QLabel *fieldLabel(const QString &text, QWidget *buddy);

// Picks an entry's icon the way the list does.
EntryIconProvider &icons();

// The entry's icon, or its first letter on a colored tile. With no name
// yet, a plain tile with emptyIcon (a line icon name).
class IconTile : public QWidget
{
public:
	explicit IconTile(const QString &emptyIcon, QWidget *parent = nullptr);
	void set(const QString &name, const QIcon &icon);
protected:
	void paintEvent(QPaintEvent *event) override;
private:
	QString m_emptyIcon;
	QString m_name;
	QIcon m_icon;
};

// A box that looks like a text box and opens a menu to choose from.
class MenuBox : public QAbstractButton
{
	Q_OBJECT
public:
	explicit MenuBox(QWidget *parent = nullptr);
	QSize sizeHint() const override;
protected:
	// What the box shows, and whether it's the "nothing chosen" text.
	virtual QString shownText() const = 0;
	virtual bool showsPlaceholder() const
	{
		return false;
	}
	virtual void openMenu() = 0;
	void paintEvent(QPaintEvent *event) override;
	void keyPressEvent(QKeyEvent *event) override;
	void enterEvent(QEnterEvent *event) override;
	void leaveEvent(QEvent *event) override;
	// Shows the menu under the box, with current highlighted.
	QAction *execMenu(QMenu &menu, QAction *current);
private:
	bool m_hover;
};

// The folder: the folders there are, "No folder" and "New folder...".
class FolderPicker : public MenuBox
{
	Q_OBJECT
public:
	explicit FolderPicker(const QStringList &folders, QWidget *parent = nullptr);
	QString folder() const
	{
		return m_folder;
	}
	void setFolder(const QString &folder);
signals:
	void folderChanged();
protected:
	QString shownText() const override;
	bool showsPlaceholder() const override;
	void openMenu() override;
private:
	QStringList m_folders;
	QString m_folder;
	void pick(const QString &folder);
};

// One of a few choices, like a field's type.
class ChoiceBox : public MenuBox
{
	Q_OBJECT
public:
	explicit ChoiceBox(const QString &accessibleName, QWidget *parent = nullptr);
	void addChoice(const QString &text, const QString &data);
	QString currentData() const;
	// Picks the choice with this data (case ignored), or the first.
	void setCurrentData(const QString &data);
signals:
	void choiceChanged();
protected:
	QString shownText() const override;
	void openMenu() override;
private:
	QString m_name;
	QList<QPair<QString, QString> > m_choices;
	int m_current;
	void updateName();
};

// A small square button with a line icon, like Copy or Remove.
ThemeButton *iconButton(const QString &icon, const QString &tip);

// The form scrolls under the fixed title and buttons.
class FormArea : public QScrollArea
{
public:
	explicit FormArea(QWidget *parent = nullptr);
};

// The title: the tile, "Edit account" and a line under it.
QWidget *makeHeader(IconTile *tile, QLabel *title, const QString &subtitle);

// Cancel and Save, under the form. Save is the accent button, with
// Ctrl S.
struct Footer {
	QWidget *widget;
	QLabel *oversized;  // shown when the entry is too big for the Signet
	ThemeButton *cancel;
	ThemeButton *save;
};
Footer makeFooter(QDialog *dialog, const QString &oversizedText);

// The design's width, and as tall as the screen allows.
void sizeDialog(QDialog *dialog, int width, int height, int minHeight);

}

#endif // ENTRYFORM_H

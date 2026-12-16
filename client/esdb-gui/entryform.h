#ifndef ENTRYFORM_H
#define ENTRYFORM_H

#include <QIcon>
#include <QScrollArea>
#include <QString>
#include <QWidget>

class EntryIconProvider;
class QDialog;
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

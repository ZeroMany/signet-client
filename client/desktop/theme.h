#ifndef THEME_H
#define THEME_H

#include <QColor>
#include <QFont>
#include <QIcon>
#include <QPixmap>
#include <QString>
#include <QVector>

class QKeySequence;
class QWidget;

class QApplication;
class QPainter;
class QRectF;

//
// The look of the desktop app: colors, sizes, fonts and line icons, as in
// the "Signet desktop concept UI" design.
//
// Sizes are written as in the design, in pixels at 96 dots per inch, and
// px() scales them for the screen, so the app looks the same size on a
// screen with 150% scaling.
//
namespace Theme {

struct Palette {
	QColor window;       // main area
	QColor sidebar;
	QColor field;        // search box, cards in the sidebar
	QColor fieldBorder;
	QColor card;         // menus, notes and the button prompt
	QColor cardBorder;
	QColor hover;        // under the mouse
	QColor line;         // thin lines between areas
	QColor text;
	QColor textSoft;     // second line of text
	QColor textFaint;    // headings and counts
	QColor buttonText;
	QColor buttonBorder;
	QColor tag;          // folder name next to an entry
	QColor success;
	QColor danger;
	QColor onAccent;     // text and icons on an accent-colored button
	QColor panel;        // the big cards (Device and backups, the unlock card)
	QColor panelBorder;
	QColor warning;      // "A CSV file is not encrypted", an old backup
	QColor dangerFill;   // the "Wipe the Signet" button
	QColor dangerBorder; // the outline of Reset... and Wipe...
	QColor dangerLine;   // the border of the "Erase the Signet" card
};

const Palette &colors();

// The accent color: buttons, highlights and the selected sidebar item.
QColor accent();
void setAccent(const QColor &color);
// The accent colors the app offers (the first one is the default).
const QVector<QColor> &accentChoices();

// a laid over b: t = 0 gives b, t = 1 gives a.
QColor mix(const QColor &a, const QColor &b, qreal t);

// How much bigger than the design the app is drawn on this screen.
qreal scale();
int px(qreal designPx);
QFont font(qreal designPx, int weight = QFont::Normal);

// A line icon from the design, drawn in one color. Names: user, copy,
// check, keyboard, more, search, plus, pin, lock, power, folder, bookmark,
// note, types, device, settings, info, close, open, eye, edit, trash, sort,
// yubikey, download, warning, chevron.
QPixmap pixmap(const QString &name, const QColor &color, int designPx = 16);
QIcon icon(const QString &name, const QColor &color, int designPx = 16);
// The Signet mark in the sidebar, in the accent color.
QPixmap brandPixmap(int designPx = 28);

// Draws a key name like "Ctrl C" in a small rounded box.
// Returns the width it used.
int drawKeyHint(QPainter *p, const QRectF &box, const QString &text, const QColor &color);
int keyHintWidth(const QString &text);
// "Ctrl Shift C" on Windows and Linux, the symbols on a Mac.
QString keyText(const QKeySequence &keys);

// Sets the colors and the style sheet of the whole app. legacySheet sizes
// the older windows (editing, settings and so on), which keep their own
// look until they get the new one.
void apply(QApplication *app, const QString &legacySheet);

// Gives a label its own font size, weight and color. (A label's own style
// beats the app's style sheet, which sizes every older label.)
void styleLabel(QWidget *label, qreal designPx, int cssWeight, const QColor &color);

}

#endif // THEME_H

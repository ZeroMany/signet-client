#ifndef THEME_H
#define THEME_H

#include <QColor>
#include <QFont>
#include <QObject>
#include <QIcon>
#include <QPixmap>
#include <QString>
#include <QVector>

class QKeySequence;
class QWidget;
class QLabel;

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
	QColor onAccent;     // text on accent()
	QColor panel;        // the big cards (Device and backups, the unlock card)
	QColor panelBorder;
	QColor warning;      // "A CSV file is not encrypted", an old backup
	QColor dangerFill;   // the "Wipe the Signet" button
	QColor dangerBorder; // the outline of Reset... and Wipe...
	QColor dangerLine;   // the border of the "Erase the Signet" card
	QColor softFill;     // a "Soft" button, the device tile in the sidebar
	QColor softBorder;
	QColor handle;       // a scroll bar or the sidebar's edge under the mouse
	QColor disabled;     // text that can't be used right now
	QColor rowHover;     // a list row under the mouse
	QColor rowButton;    // a row's buttons when the row is selected
	QColor rowButtonBorder;
	QColor iconTile;     // behind an entry's icon
	QColor iconTileBorder;
	QColor midlight;
	QColor switchOff;    // the track of a switch that is off
	QColor knobOff;      // and its knob
	QColor inset;        // a box set into a panel: a note, the unlock picture
	QColor sidebarHover; // a sidebar item under the mouse
	// A shown password's characters, by kind (small letters are in
	// text), and the strength indicator's chips.
	QColor charUpper;
	QColor charDigit;
	QColor charSymbol;
};

// Dark is the design's look, and the default. System follows the
// computer's own light or dark setting.
enum Mode {
	Dark,
	Light,
	System
};

// The colors of the current look.
const Palette &colors();
Mode mode();
// Whether the light colors are in use (for System, what the computer uses).
bool isLight();
// Switches between dark and light. Everything on screen changes right
// away: painted widgets pick the new colors up as they draw, and the
// colors in style sheets are swapped for their light or dark match.
void setMode(Mode mode);
// "dark", "light" or "system", as kept in the settings file.
QString modeName(Mode mode);
Mode modeFromName(const QString &name);

// The accent color: buttons, highlights and the selected sidebar item.
// In the light look it's a deeper shade of the chosen color, so text and
// lines in it are easy to read on white.
QColor accent();
// The accent color as a background: filled buttons, switches, the chosen
// segment. It's the chosen color itself where accent() has to be lighter to
// be read as text, like the icon's green in the dark look.
QColor accentFill();
QColor fillFor(const QColor &chosen);
// Text and icons on accentFill().
QColor onAccentFill();
QColor inkOn(const QColor &fill);
// The color that was chosen, one of accentChoices() or the user's own.
QColor chosenAccent();
void setAccent(const QColor &color);
// How a chosen accent color is shown in the current look.
QColor accentFor(const QColor &chosen);
// The accent colors the app offers (the first one is the default).
const QVector<QColor> &accentChoices();

// Tells widgets that keep colors of their own (a style sheet with a mix of
// the accent, say) that the accent or the look changed.
class Notifier : public QObject
{
	Q_OBJECT
public:
	static Notifier *get();
signals:
	void changed();
};

// a laid over b: t = 0 gives b, t = 1 gives a.
QColor mix(const QColor &a, const QColor &b, qreal t);

// How much bigger than the design the app is drawn on this screen.
qreal scale();
int px(qreal designPx);
QFont font(qreal designPx, int weight = QFont::Normal);

// A line icon from the design, drawn in one color. Names: user, copy,
// check, keyboard, more, search, plus, pin, lock, power, folder, bookmark,
// note, types, device, settings, info, close, open, eye, edit, trash, sort,
// yubikey, download, warning, chevron, generate, eyeOff.
QPixmap pixmap(const QString &name, const QColor &color, int designPx = 16);
QIcon icon(const QString &name, const QColor &color, int designPx = 16);
// Shows a line icon in a label, and keeps it in the right color when the
// look changes.
void setIconPixmap(QLabel *label, const QString &name, const QColor &color, int designPx = 16);
// The app's icon (images/signet-vibe*), for the sidebar and the unlock
// screens.
QPixmap brandPixmap(int designPx = 28);
// The app's icon for windows, the taskbar and the system tray, in every
// size they use.
QIcon appIcon();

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

#include "theme.h"

#include <QApplication>
#include <QFile>
#include <QLabel>
#include <QProcess>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>
#include <QtMath>
#include <QGuiApplication>
#include <QHash>
#include <QKeySequence>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QScreen>
#include <QSvgRenderer>
#include <QVector>
#include <QWidget>

namespace Theme {

static QColor s_accent;       // as chosen
static QColor s_shownAccent;  // as shown in the current look
static Mode s_mode = Dark;
static bool s_light = false;
static QApplication *s_app = nullptr;
static QString s_legacySheet;
static QColor s_systemWindow;  // the desktop's window color, before the app's

static Palette darkPalette()
{
	Palette p;
	p.window = QColor("#0E1013");
	p.sidebar = QColor("#121418");
	p.field = QColor("#1A1E24");
	p.fieldBorder = QColor("#2A3038");
	p.card = QColor("#1F242B");
	p.cardBorder = QColor("#343A44");
	p.hover = QColor("#2A3038");
	p.line = QColor("#22262D");
	p.text = QColor("#E8EAEE");
	p.textSoft = QColor("#A4ABB6");
	p.textFaint = QColor("#858E9A");
	p.buttonText = QColor("#C9CED6");
	p.buttonBorder = QColor("#3A414B");
	p.tag = QColor("#20252C");
	p.success = QColor("#63D297");
	p.danger = QColor("#FF8A80");
	p.onAccent = QColor("#17130A");
	p.panel = QColor("#15181D");
	p.panelBorder = QColor("#262B33");
	p.warning = QColor("#F5A35C");
	p.dangerFill = QColor("#E5534B");
	p.dangerBorder = QColor("#6A3A3A");
	p.dangerLine = QColor("#4A2D2D");
	p.softFill = QColor("#252A32");
	p.softBorder = QColor("#323842");
	p.handle = QColor("#5A626E");
	p.disabled = QColor("#5A626E");
	p.rowHover = QColor("#13161A");
	p.rowButton = QColor("#222730");
	p.rowButtonBorder = QColor("#363C46");
	p.iconTile = QColor("#F0F3F6");
	p.iconTileBorder = QColor(0, 0, 0, 0);
	p.midlight = QColor("#2E343D");
	p.switchOff = QColor("#3A414B");
	p.knobOff = QColor("#C9CED6");
	p.inset = QColor("#1A1E24");
	p.sidebarHover = QColor("#1A1E24");
	p.charUpper = QColor("#7DB4FF");
	p.charDigit = QColor("#F2B84B");
	p.charSymbol = QColor("#F08BC4");
	return p;
}

// The light look: white panels on a pale gray window. Every text color
// reads at 4.5:1 or more on the window, the sidebar and the panels.
static Palette lightPalette()
{
	Palette p;
	p.window = QColor("#F5F6F8");
	p.sidebar = QColor("#ECEEF1");
	p.field = QColor("#FFFFFF");
	p.fieldBorder = QColor("#CBD1D9");
	p.card = QColor("#FFFFFF");
	p.cardBorder = QColor("#D3D8DF");
	p.hover = QColor("#E3E6EB");
	p.line = QColor("#DFE3E8");
	p.text = QColor("#15181D");
	p.textSoft = QColor("#4F5763");
	p.textFaint = QColor("#5B6370");
	p.buttonText = QColor("#2B3038");
	p.buttonBorder = QColor("#C6CCD5");
	p.tag = QColor("#E6E9ED");
	p.success = QColor("#137443");
	p.danger = QColor("#BE2B21");
	p.onAccent = QColor("#FFFFFF");
	p.panel = QColor("#FFFFFF");
	p.panelBorder = QColor("#DCE0E6");
	p.warning = QColor("#9A4D08");
	p.dangerFill = QColor("#C42F26");
	p.dangerBorder = QColor("#E3A39D");
	p.dangerLine = QColor("#F0D0CC");
	p.softFill = QColor("#EEF0F3");
	p.softBorder = QColor("#D3D8DF");
	p.handle = QColor("#A0A7B1");
	p.disabled = QColor("#A0A7B1");
	p.rowHover = QColor("#EBEDF1");
	p.rowButton = QColor("#FFFFFF");
	p.rowButtonBorder = QColor("#C6CCD5");
	p.iconTile = QColor("#FFFFFF");
	p.iconTileBorder = QColor("#DCE0E6");
	p.midlight = QColor("#D3D8DF");
	p.switchOff = QColor("#BFC6CF");
	p.knobOff = QColor("#FFFFFF");
	p.inset = QColor("#F0F2F5");
	p.sidebarHover = QColor("#E1E4E9");
	p.charUpper = QColor("#1457B8");
	p.charDigit = QColor("#8A5A00");
	p.charSymbol = QColor("#A3256F");
	return p;
}

static const Palette &dark()
{
	static Palette p = darkPalette();
	return p;
}

static const Palette &light()
{
	static Palette p = lightPalette();
	return p;
}

const Palette &colors()
{
	return s_light ? light() : dark();
}

Notifier *Notifier::get()
{
	static Notifier notifier;
	return &notifier;
}

const QVector<QColor> &accentChoices()
{
	static QVector<QColor> list;
	if (list.isEmpty()) {
		const char *hex[] = {
			"#28762A", // the green of the app's icon
			"#E3B65C", "#F4A261", "#F28DB2", "#D59BF6",
			"#A99BFF", "#7FB2FF", "#5CC8F0", "#5FD4C4",
			"#7DD37F", "#C2D86A", "#D8C3A5", "#C9CED6"
		};
		for (const char *h : hex) {
			list.append(QColor(h));
		}
	}
	return list;
}

// Relative luminance and contrast ratio, as in WCAG 2.
static qreal luminance(const QColor &color)
{
	auto channel = [](qreal v) {
		return v <= 0.04045 ? v / 12.92 : qPow((v + 0.055) / 1.055, 2.4);
	};
	return 0.2126 * channel(color.redF()) + 0.7152 * channel(color.greenF()) + 0.0722 * channel(color.blueF());
}

static qreal contrast(const QColor &a, const QColor &b)
{
	qreal la = luminance(a), lb = luminance(b);
	return (qMax(la, lb) + 0.05) / (qMin(la, lb) + 0.05);
}

QColor accentFor(const QColor &chosen)
{
	QColor base = chosen.isValid() ? chosen : accentChoices().first();
	// Most accents are light, made for the dark look, and the icon's green
	// is dark, made for the light one. In the other look they're darkened
	// or lightened, keeping their hue, until text in them reads at 4.5:1:
	// on the tint of a selected sidebar item in the light look, on a card
	// in the dark one.
	QColor hsl = base.toHsl();
	qreal h = hsl.hslHueF(), sat = hsl.hslSaturationF(), l = hsl.lightnessF();
	if (h < 0) {
		h = 0;
	}
	QColor ref(s_light ? "#E6E9EE" : "#1F242B");
	qreal step = s_light ? -0.01 : 0.01;
	QColor c = base;
	while (l > 0 && l < 1 && contrast(c, ref) < 4.5) {
		l = qBound(0.0, l + step, 1.0);
		c = QColor::fromHslF(h, sat, l);
	}
	return c.toRgb();
}

QColor fillFor(const QColor &chosen)
{
	return s_light || !chosen.isValid() ? accentFor(chosen) : chosen;
}

QColor inkOn(const QColor &fill)
{
	return contrast(colors().onAccent, fill) >= 4.5 ? colors().onAccent : QColor(Qt::white);
}

QColor accentFill()
{
	return fillFor(chosenAccent());
}

QColor onAccentFill()
{
	return inkOn(accentFill());
}

QColor chosenAccent()
{
	return s_accent.isValid() ? s_accent : accentChoices().first();
}

QColor accent()
{
	if (!s_shownAccent.isValid()) {
		s_shownAccent = accentFor(chosenAccent());
	}
	return s_shownAccent;
}

Mode mode()
{
	return s_mode;
}

bool isLight()
{
	return s_light;
}

QString modeName(Mode m)
{
	switch (m) {
	case Light:
		return "light";
	case System:
		return "system";
	default:
		return "dark";
	}
}

Mode modeFromName(const QString &name)
{
	if (name == "light") {
		return Light;
	}
	if (name == "system") {
		return System;
	}
	return Dark;
}

static void applyToApp();
static void swapColors(const Palette &from, const QColor &fromAccent);
static bool systemIsLight();

// Follows the computer's setting while the mode is System: it's looked at
// again whenever the app comes to the front, or the computer says its
// look changed.
class SystemWatcher : public QObject
{
public:
	static void install()
	{
		static SystemWatcher *watcher = nullptr;
		if (!watcher && qApp) {
			watcher = new SystemWatcher(qApp);
			qApp->installEventFilter(watcher);
			connect(qApp, &QGuiApplication::applicationStateChanged, watcher, [](Qt::ApplicationState state) {
				if (state == Qt::ApplicationActive) {
					recheck();
				}
			});
		}
	}
	static void recheck()
	{
		if (s_mode == System && systemIsLight() != s_light) {
			setMode(System);
		}
	}
protected:
	explicit SystemWatcher(QObject *parent) : QObject(parent) {}
	bool eventFilter(QObject *watched, QEvent *event) override
	{
		if (event->type() == QEvent::ThemeChange && watched->isWidgetType() &&
		    static_cast<QWidget *>(watched)->isWindow()) {
			QTimer::singleShot(0, qApp, []() { recheck(); });
		}
		return false;
	}
};

void setMode(Mode m)
{
	s_mode = m;
	bool light = (m == Light) || (m == System && systemIsLight());
	if (m == System) {
		SystemWatcher::install();
	}
	if (light == s_light) {
		return;
	}
	const Palette &before = colors();
	QColor accentBefore = accent();
	s_light = light;
	s_shownAccent = accentFor(chosenAccent());
	swapColors(before, accentBefore);
}

void setAccent(const QColor &color)
{
	QColor before = accent();
	s_accent = color.isValid() ? color : accentChoices().first();
	s_shownAccent = accentFor(s_accent);
	if (s_shownAccent != before) {
		swapColors(colors(), before);
	}
}

// Swaps the old look's colors for the new one's everywhere they are kept
// rather than painted: the app's palette and style sheet, the style sheets
// widgets set on themselves, and icons drawn into labels.
static void swapColors(const Palette &from, const QColor &fromAccent)
{
	if (!qApp) {
		return;
	}
	applyToApp();

	// Each old color and the new color it becomes. The text colors come
	// first, so a color two roles share goes to the text role, and the
	// accent last (the silver one is also the dark look's button text).
	const Palette &to = colors();
	QList<QPair<QRgb, QColor> > map;
	auto add = [&map](const QColor &a, const QColor &b) {
		for (const auto &m : map) {
			if (m.first == a.rgb()) {
				return;
			}
		}
		map.append(qMakePair(a.rgb(), b));
	};
	add(from.text, to.text);
	add(from.textSoft, to.textSoft);
	add(from.textFaint, to.textFaint);
	add(from.buttonText, to.buttonText);
	add(from.success, to.success);
	add(from.danger, to.danger);
	add(from.warning, to.warning);
	add(from.onAccent, to.onAccent);
	add(from.disabled, to.disabled);
	add(from.window, to.window);
	add(from.sidebar, to.sidebar);
	add(from.panel, to.panel);
	add(from.field, to.field);
	add(from.card, to.card);
	add(from.buttonBorder, to.buttonBorder);
	add(from.fieldBorder, to.fieldBorder);
	add(from.cardBorder, to.cardBorder);
	add(from.panelBorder, to.panelBorder);
	add(from.hover, to.hover);
	add(from.line, to.line);
	add(from.tag, to.tag);
	add(from.dangerFill, to.dangerFill);
	add(from.dangerBorder, to.dangerBorder);
	add(from.dangerLine, to.dangerLine);
	add(from.softFill, to.softFill);
	add(from.softBorder, to.softBorder);
	add(fromAccent, accent());
	auto swap = [&map](const QColor &color) -> QColor {
		for (const auto &m : map) {
			if (m.first == color.rgb()) {
				QColor c = m.second;
				c.setAlpha(color.alpha());
				return c;
			}
		}
		return color;
	};

	static const QRegularExpression hex("#[0-9A-Fa-f]{8}\\b|#[0-9A-Fa-f]{6}\\b");
	for (QWidget *w : QApplication::allWidgets()) {
		QString sheet = w->styleSheet();
		if (!sheet.isEmpty() && sheet.contains('#')) {
			QString out;
			int last = 0;
			QRegularExpressionMatchIterator it = hex.globalMatch(sheet);
			while (it.hasNext()) {
				QRegularExpressionMatch m = it.next();
				QString token = m.captured();
				QColor c(token);
				out += sheet.mid(last, m.capturedStart() - last);
				out += c.isValid() ? swap(c).name(token.size() == 9 ? QColor::HexArgb : QColor::HexRgb) : token;
				last = m.capturedEnd();
			}
			out += sheet.mid(last);
			if (out != sheet) {
				w->setStyleSheet(out);
			}
		}
		// A label showing one of the line icons (see iconPixmap()).
		QVariant icon = w->property("themeIcon");
		QLabel *label = qobject_cast<QLabel *>(w);
		if (icon.isValid() && label) {
			QColor c = swap(w->property("themeIconColor").value<QColor>());
			label->setPixmap(pixmap(icon.toString(), c, w->property("themeIconSize").toInt()));
			label->setProperty("themeIconColor", c);
		}
		w->update();
	}
	emit Notifier::get()->changed();
}

static bool systemIsLight()
{
#if defined(Q_OS_WIN)
	QSettings s("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
		    QSettings::NativeFormat);
	return s.value("AppsUseLightTheme", 1).toInt() != 0;
#elif defined(Q_OS_MACOS)
	// "Dark" when the Mac is in dark mode; nothing (and an error) in light.
	QProcess p;
	p.start("defaults", QStringList() << "read" << "-g" << "AppleInterfaceStyle");
	if (p.waitForFinished(1000)) {
		return !QString::fromUtf8(p.readAllStandardOutput()).contains("Dark", Qt::CaseInsensitive);
	}
	return true;
#else
	QString desktop = qgetenv("XDG_CURRENT_DESKTOP");
	if (desktop.contains("KDE", Qt::CaseInsensitive)) {
		// KDE keeps its colors in kdeglobals: "BackgroundNormal=r,g,b".
		QSettings kde(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/kdeglobals",
			      QSettings::IniFormat);
		QStringList rgb = kde.value("Colors:Window/BackgroundNormal").toStringList();
		if (rgb.size() >= 3) {
			return QColor(rgb.at(0).toInt(), rgb.at(1).toInt(), rgb.at(2).toInt()).lightness() >= 128;
		}
	}
	QString gsettings = QStandardPaths::findExecutable("gsettings");
	if (!gsettings.isEmpty()) {
		// GNOME and the desktops built on it.
		auto read = [&gsettings](const QString &key) {
			QProcess p;
			p.start(gsettings, QStringList() << "get" << "org.gnome.desktop.interface" << key);
			return p.waitForFinished(1000) ? QString::fromUtf8(p.readAllStandardOutput()).trimmed() : QString();
		};
		QString scheme = read("color-scheme");
		if (scheme.contains("dark")) {
			return false;
		}
		if (read("gtk-theme").contains("dark", Qt::CaseInsensitive)) {
			return false;
		}
		if (!scheme.isEmpty()) {
			return true;
		}
	}
	QString gtkTheme = qgetenv("GTK_THEME");
	if (!gtkTheme.isEmpty()) {
		return !gtkTheme.contains("dark", Qt::CaseInsensitive);
	}
	// What the desktop gave Qt before the app set its own colors.
	return !s_systemWindow.isValid() || s_systemWindow.lightness() >= 128;
#endif
}

QColor mix(const QColor &a, const QColor &b, qreal t)
{
	t = qBound(0.0, t * a.alphaF(), 1.0);
	return QColor::fromRgbF(a.redF() * t + b.redF() * (1 - t),
				a.greenF() * t + b.greenF() * (1 - t),
				a.blueF() * t + b.blueF() * (1 - t),
				b.alphaF() + (1 - b.alphaF()) * t);
}

qreal scale()
{
	static qreal s = 0;
	if (s == 0) {
#if defined(Q_OS_MACOS) || QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
		// macOS already works in points, and Qt 6 scales everything for
		// the screen's scaling setting itself.
		s = 1;
#else
		// Qt 5 with its own scaling turned off (see main.cpp): follow the
		// screen's scaling setting here.
		QScreen *screen = QGuiApplication::primaryScreen();
		qreal dpi = screen ? screen->logicalDotsPerInch() : 96;
		s = qBound(1.0, dpi / 96.0, 3.0);
#endif
	}
	return s;
}

int px(qreal designPx)
{
	return qRound(designPx * scale());
}

QFont font(qreal designPx, int weight)
{
	QFont f = QApplication::font();
	f.setPixelSize(qMax(1, px(designPx)));
	f.setWeight(static_cast<QFont::Weight>(weight));
	return f;
}

//
// Icons. The shapes are the design's 24 x 24 line icons.
//
struct Shape {
	const char *markup;
	qreal stroke;
};

static const QHash<QString, Shape> &shapes()
{
	static QHash<QString, Shape> s;
	if (s.isEmpty()) {
		s.insert("user", {"<circle cx='12' cy='8' r='4'/><path d='M4 21a8 8 0 0 1 16 0'/>", 1.9});
		s.insert("copy", {"<rect x='9' y='9' width='12' height='12' rx='2.5'/><path d='M5 15V5.5A2.5 2.5 0 0 1 7.5 3H15'/>", 1.9});
		s.insert("check", {"<path d='M5 12.5l4.5 4.5L19 7.5'/>", 2.4});
		s.insert("keyboard", {"<rect x='2' y='6' width='20' height='12' rx='2.5'/><path d='M6 10h.01M10 10h.01M14 10h.01M18 10h.01M7.5 14h9'/>", 1.9});
		s.insert("more", {"<circle cx='5' cy='12' r='1.7' fill='currentColor' stroke='none'/><circle cx='12' cy='12' r='1.7' fill='currentColor' stroke='none'/><circle cx='19' cy='12' r='1.7' fill='currentColor' stroke='none'/>", 1.9});
		s.insert("search", {"<circle cx='11' cy='11' r='7'/><path d='M20 20l-3.5-3.5'/>", 1.9});
		s.insert("plus", {"<path d='M12 5v14M5 12h14'/>", 2.2});
		s.insert("pin", {"<path d='M12 16v6M8.5 3h7l-1.2 5.5L18 12.5H6l3.7-4z'/>", 2});
		s.insert("lock", {"<rect x='4' y='11' width='16' height='10' rx='2'/><path d='M8 11V7a4 4 0 0 1 8 0v4'/>", 1.9});
		s.insert("power", {"<path d='M12 3v8'/><path d='M6.4 6.6a8 8 0 1 0 11.2 0'/>", 1.9});
		s.insert("folder", {"<path d='M3 6.5A1.5 1.5 0 0 1 4.5 5H9l2 2h8.5A1.5 1.5 0 0 1 21 8.5v9a1.5 1.5 0 0 1-1.5 1.5h-15A1.5 1.5 0 0 1 3 17.5z'/>", 1.9});
		s.insert("bookmark", {"<path d='M6 3h12v18l-6-4-6 4z'/>", 1.8});
		s.insert("note", {"<path d='M5 3h10l4 4v14H5z'/><path d='M9 12h6M9 16h6'/>", 1.8});
		s.insert("types", {"<rect x='3' y='3' width='7.5' height='7.5' rx='1.5'/><rect x='13.5' y='3' width='7.5' height='7.5' rx='1.5'/><rect x='3' y='13.5' width='7.5' height='7.5' rx='1.5'/><path d='M17.25 14v6.5M14 17.25h6.5'/>", 1.8});
		s.insert("device", {"<path d='M9 2h6v5H9z'/><rect x='6' y='7' width='12' height='15' rx='3'/><circle cx='12' cy='15' r='2.6'/>", 1.8});
		s.insert("settings", {"<path d='M4 6h9M17 6h3M4 12h3M11 12h9M4 18h11M19 18h1'/><circle cx='15' cy='6' r='2'/><circle cx='9' cy='12' r='2'/><circle cx='17' cy='18' r='2'/>", 1.8});
		s.insert("info", {"<circle cx='12' cy='12' r='9'/><path d='M12 11v5M12 8h.01'/>", 1.8});
		s.insert("close", {"<path d='M6 6l12 12M18 6L6 18'/>", 2});
		s.insert("open", {"<path d='M14 4h6v6M20 4l-9 9M18 14v5a1 1 0 0 1-1 1H5a1 1 0 0 1-1-1V7a1 1 0 0 1 1-1h5'/>", 2});
		s.insert("yubikey", {"<rect x='2' y='8' width='20' height='8' rx='3'/><circle cx='16' cy='12' r='2'/>", 1.7});
		s.insert("eye", {"<path d='M2 12s3.6-7 10-7 10 7 10 7-3.6 7-10 7S2 12 2 12z'/><circle cx='12' cy='12' r='3'/>", 1.9});
		s.insert("edit", {"<path d='M4 20h4L19 9l-4-4L4 16z'/><path d='M13.5 6.5l4 4'/>", 1.9});
		s.insert("sort", {"<path d='M7 4v16M3.5 16.5L7 20l3.5-3.5M14 6h7M14 12h5M14 18h3'/>", 1.9});
		s.insert("download", {"<path d='M12 4v11M7.5 10.5L12 15l4.5-4.5M4 19h16'/>", 2.1});
		s.insert("warning", {"<path d='M12 3l10 18H2z'/><path d='M12 10v5M12 18h.01'/>", 2});
		s.insert("chevron", {"<path d='M6 9l6 6 6-6'/>", 2});
		s.insert("generate", {"<path d='M20 11a8 8 0 0 0-14.6-4.5L4 8M4 4v4h4M4 13a8 8 0 0 0 14.6 4.5L20 16M20 20v-4h-4'/>", 2});
		s.insert("eyeOff", {"<path d='M3 3l18 18'/><path d='M10.6 5.1A10.6 10.6 0 0 1 12 5c6.4 0 10 7 10 7a17 17 0 0 1-3.2 4.1M6.6 6.6C3.8 8.4 2 12 2 12s3.6 7 10 7a9.7 9.7 0 0 0 5.4-1.6'/><path d='M9.9 9.9a3 3 0 0 0 4.2 4.2'/>", 1.9});
		s.insert("trash", {"<path d='M4 7h16M10 11v6M14 11v6M6 7l1 13h10l1-13M9 7V4h6v3'/>", 1.9});
	}
	return s;
}

static QPixmap renderSvg(const QByteArray &svg, int size)
{
	qreal dpr = qApp ? qApp->devicePixelRatio() : 1;
	int side = qMax(1, qRound(size * dpr));
	QPixmap pm(side, side);
	pm.fill(Qt::transparent);
	QSvgRenderer renderer(svg);
	QPainter p(&pm);
	p.setRenderHint(QPainter::Antialiasing);
	renderer.render(&p);
	p.end();
	pm.setDevicePixelRatio(dpr);
	return pm;
}

QPixmap pixmap(const QString &name, const QColor &color, int designPx)
{
	static QHash<QString, QPixmap> cache;
	int size = px(designPx);
	QString key = name + "|" + color.name(QColor::HexArgb) + "|" + QString::number(size);
	auto found = cache.constFind(key);
	if (found != cache.constEnd()) {
		return *found;
	}
	auto shape = shapes().constFind(name);
	if (shape == shapes().constEnd()) {
		return QPixmap();
	}
	QString hex = color.name(QColor::HexRgb);
	QString opacity = QString::number(color.alphaF(), 'f', 3);
	QString inner = QString::fromLatin1(shape->markup);
	inner.replace("currentColor", hex);
	QString svg = QString("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' width='%1' height='%1' "
			      "fill='none' stroke='%2' stroke-opacity='%3' fill-opacity='%3' stroke-width='%4' "
			      "stroke-linecap='round' stroke-linejoin='round'>%5</svg>")
			.arg(size).arg(hex).arg(opacity).arg(shape->stroke).arg(inner);
	QPixmap pm = renderSvg(svg.toUtf8(), size);
	cache.insert(key, pm);
	return pm;
}

void setIconPixmap(QLabel *label, const QString &name, const QColor &color, int designPx)
{
	label->setPixmap(pixmap(name, color, designPx));
	label->setProperty("themeIcon", name);
	label->setProperty("themeIconColor", color);
	label->setProperty("themeIconSize", designPx);
}

QIcon icon(const QString &name, const QColor &color, int designPx)
{
	QIcon icn;
	icn.addPixmap(pixmap(name, color, designPx), QIcon::Normal);
	icn.addPixmap(pixmap(name, colors().textFaint, designPx), QIcon::Disabled);
	return icn;
}

// The icon has a simpler drawing for 24 pixels and smaller. The large one
// is a picture made by images/make-icons.sh, because Qt leaves out the dots
// along the key when it draws the .svg file.
static QPixmap appIconPixmap(int size)
{
	if (size <= 24) {
		QFile f(":/images/signet-vibe-small.svg");
		return f.open(QFile::ReadOnly) ? renderSvg(f.readAll(), size) : QPixmap();
	}
	static const QImage large(":/images/signet-vibe.png");
	qreal dpr = qApp ? qApp->devicePixelRatio() : 1;
	int side = qRound(size * dpr);
	QPixmap pm = QPixmap::fromImage(large.scaled(side, side, Qt::KeepAspectRatio, Qt::SmoothTransformation));
	pm.setDevicePixelRatio(dpr);
	return pm;
}

QPixmap brandPixmap(int designPx)
{
	return appIconPixmap(px(designPx));
}

QIcon appIcon()
{
	QIcon icn;
	for (int size : {16, 20, 22, 24, 32, 40, 48, 64, 128, 256}) {
		icn.addPixmap(appIconPixmap(size));
	}
	return icn;
}

QString keyText(const QKeySequence &keys)
{
	QString text = keys.toString(QKeySequence::NativeText);
#ifndef Q_OS_MACOS
	text.replace("+", " ");
#endif
	return text;
}

int keyHintWidth(const QString &text)
{
	QFontMetrics fm(font(11, QFont::DemiBold));
	return fm.horizontalAdvance(text) + px(12);
}

int drawKeyHint(QPainter *p, const QRectF &box, const QString &text, const QColor &color)
{
	p->save();
	QFont f = font(11, QFont::DemiBold);
	p->setFont(f);
	int w = keyHintWidth(text);
	int h = QFontMetrics(f).height() + px(2);
	QRectF r(box.left(), box.center().y() - h / 2.0, w, h);
	p->setRenderHint(QPainter::Antialiasing);
	p->setPen(QPen(colors().buttonBorder, 1));
	p->setBrush(Qt::NoBrush);
	p->drawRoundedRect(r.adjusted(0.5, 0.5, -0.5, -0.5), px(5), px(5));
	p->setPen(color);
	p->drawText(r, Qt::AlignCenter, text);
	p->restore();
	return w;
}

void styleLabel(QWidget *label, qreal designPx, int cssWeight, const QColor &color)
{
	label->setStyleSheet(QString("font-size: %1px; font-weight: %2; color: %3; margin: 0; background: transparent")
			     .arg(px(designPx)).arg(cssWeight).arg(color.name(QColor::HexArgb)));
}

static void applyToApp()
{
	QApplication *app = s_app;
	if (!app) {
		return;
	}
	const QString &legacySheet = s_legacySheet;
	const Palette &c = colors();
	QColor acc = accent();
	QColor fill = accentFill();
	QPalette pal;
	QColor dialog = c.panel;
	QColor disabled = c.disabled;
	pal.setColor(QPalette::Window, dialog);
	pal.setColor(QPalette::WindowText, c.text);
	pal.setColor(QPalette::Base, c.field);
	pal.setColor(QPalette::AlternateBase, c.card);
	pal.setColor(QPalette::ToolTipBase, c.card);
	pal.setColor(QPalette::ToolTipText, c.text);
	pal.setColor(QPalette::Text, c.text);
	pal.setColor(QPalette::PlaceholderText, c.textFaint);
	pal.setColor(QPalette::Button, c.rowButton);
	pal.setColor(QPalette::ButtonText, c.text);
	pal.setColor(QPalette::BrightText, s_light ? QColor(Qt::black) : QColor(Qt::white));
	pal.setColor(QPalette::Light, c.buttonBorder);
	pal.setColor(QPalette::Midlight, c.midlight);
	pal.setColor(QPalette::Mid, c.panelBorder);
	pal.setColor(QPalette::Dark, c.window);
	pal.setColor(QPalette::Shadow, s_light ? QColor("#A0A7B1") : QColor(Qt::black));
	pal.setColor(QPalette::Highlight, acc);
	pal.setColor(QPalette::HighlightedText, c.onAccent);
	pal.setColor(QPalette::Link, acc);
	pal.setColor(QPalette::LinkVisited, acc);
	pal.setColor(QPalette::Disabled, QPalette::WindowText, disabled);
	pal.setColor(QPalette::Disabled, QPalette::Text, disabled);
	pal.setColor(QPalette::Disabled, QPalette::ButtonText, disabled);
	app->setPalette(pal);

	auto n = [](qreal v) { return QString::number(px(v)); };
	QString card = c.card.name();
	QString border = c.cardBorder.name();
	QString text = c.text.name();
	QString sheet = legacySheet +
		"errorText { color: " + c.danger.name() + " }\n"
		"QToolTip { color: " + text + "; background: " + card + "; border: 1px solid " + border + "; padding: " + n(4) + "px " + n(6) + "px }\n"
		"QMenuBar { background: " + c.sidebar.name() + "; color: " + c.buttonText.name() + "; border-bottom: 1px solid " + c.line.name() + " }\n"
		"QMenuBar::item { padding: " + n(4) + "px " + n(10) + "px; background: transparent }\n"
		"QMenuBar::item:selected { background: " + c.hover.name() + "; color: " + text + " }\n"
		"QMenu { background: " + card + "; color: " + text + "; border: 1px solid " + border + "; padding: " + n(6) + "px; font-size: " + n(13) + "px }\n"
		"QMenu::item { padding: " + n(8) + "px " + n(28) + "px " + n(8) + "px " + n(10) + "px; border-radius: " + n(8) + "px }\n"
		"QMenu::item:selected { background: " + c.hover.name() + " }\n"
		"QMenu::item:disabled { color: " + c.textSoft.name() + " }\n"
		"QMenu::separator { height: 1px; background: " + border + "; margin: " + n(4) + "px " + n(6) + "px }\n"
		"QScrollBar:vertical { background: transparent; width: " + n(10) + "px; margin: 0 }\n"
		"QScrollBar::handle:vertical { background: " + c.buttonBorder.name() + "; min-height: " + n(32) + "px; border-radius: " + n(3) + "px; margin: 0 " + n(2) + "px }\n"
		"QScrollBar::handle:vertical:hover { background: " + c.handle.name() + " }\n"
		"QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0 }\n"
		"QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent }\n"
		// Message boxes (see messageboxstyle.h): the panel, and buttons
		// like ThemeButton's, the default one in the accent color.
		"QMessageBox { background: " + c.panel.name() + " }\n"
		"QMessageBox QLabel { color: " + text + "; margin: 0 }\n"
		"QMessageBox QCheckBox { color: " + text + "; font-size: " + n(13) + "px }\n"
		"QMessageBox QPushButton { min-height: " + n(38) + "px; min-width: " + n(64) + "px; padding: 0 " + n(16) + "px; "
		"border-radius: " + n(10) + "px; border: 1px solid " + c.buttonBorder.name() + "; background: " + c.field.name() + "; "
		"color: " + c.buttonText.name() + "; font-size: " + n(14) + "px; font-weight: 600 }\n"
		"QMessageBox QPushButton:hover { background: " + c.hover.name() + " }\n"
		"QMessageBox QPushButton:focus { border: 1px solid " + mix(acc, c.field, 0.7).name() + " }\n"
		"QMessageBox QPushButton:default { background: " + fill.name() + "; border: 1px solid " + fill.name() + "; color: " + onAccentFill().name() + " }\n"
		"QMessageBox QPushButton:default:hover { background: " + mix(fill, c.text, 0.88).name() + " }\n";
	app->setStyleSheet(sheet);
}

void apply(QApplication *app, const QString &legacySheet)
{
	if (!s_app) {
		// Before the app's own colors replace them: the desktop's, for
		// System on a Linux desktop that doesn't say.
		s_systemWindow = app->palette().color(QPalette::Window);
		s_app = app;
	}
	s_legacySheet = legacySheet;
	applyToApp();
}

}

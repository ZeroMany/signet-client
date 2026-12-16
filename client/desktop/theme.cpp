#include "theme.h"

#include <QApplication>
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

static QColor s_accent;

const Palette &colors()
{
	static Palette p;
	static bool ready = false;
	if (!ready) {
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
		ready = true;
	}
	return p;
}

const QVector<QColor> &accentChoices()
{
	static QVector<QColor> list;
	if (list.isEmpty()) {
		const char *hex[] = {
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

QColor accent()
{
	if (!s_accent.isValid()) {
		return accentChoices().first();
	}
	return s_accent;
}

void setAccent(const QColor &color)
{
	s_accent = color.isValid() ? color : accentChoices().first();
	if (qApp) {
		QPalette pal = qApp->palette();
		pal.setColor(QPalette::Highlight, s_accent);
		pal.setColor(QPalette::Link, s_accent);
		qApp->setPalette(pal);
	}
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
#ifdef Q_OS_MACOS
		// macOS already works in points.
		s = 1;
#else
		// The app turns off Qt's own scaling (see main.cpp), so follow the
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
	f.setWeight(weight);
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

QIcon icon(const QString &name, const QColor &color, int designPx)
{
	QIcon icn;
	icn.addPixmap(pixmap(name, color, designPx), QIcon::Normal);
	icn.addPixmap(pixmap(name, colors().textFaint, designPx), QIcon::Disabled);
	return icn;
}

QPixmap brandPixmap(int designPx)
{
	QString a = accent().name(QColor::HexRgb);
	QString ink = colors().onAccent.name(QColor::HexRgb);
	int size = px(designPx);
	QString svg = QString("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 28 28' width='%1' height='%1'>"
			      "<circle cx='14' cy='14' r='13' fill='%2'/>"
			      "<circle cx='14' cy='14' r='8.5' fill='none' stroke='%3' stroke-width='1.6'/>"
			      "<circle cx='14' cy='12.2' r='2.2' fill='%3'/>"
			      "<path d='M12.9 13.5h2.2l.7 4.3h-3.6z' fill='%3'/></svg>")
			.arg(size).arg(a).arg(ink);
	return renderSvg(svg.toUtf8(), size);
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

void apply(QApplication *app, const QString &legacySheet)
{
	const Palette &c = colors();
	QColor acc = accent();
	QPalette pal;
	QColor dialog("#15181D");
	QColor disabled("#5A626E");
	pal.setColor(QPalette::Window, dialog);
	pal.setColor(QPalette::WindowText, c.text);
	pal.setColor(QPalette::Base, c.field);
	pal.setColor(QPalette::AlternateBase, c.card);
	pal.setColor(QPalette::ToolTipBase, c.card);
	pal.setColor(QPalette::ToolTipText, c.text);
	pal.setColor(QPalette::Text, c.text);
	pal.setColor(QPalette::PlaceholderText, c.textFaint);
	pal.setColor(QPalette::Button, QColor("#222730"));
	pal.setColor(QPalette::ButtonText, c.text);
	pal.setColor(QPalette::BrightText, Qt::white);
	pal.setColor(QPalette::Light, c.buttonBorder);
	pal.setColor(QPalette::Midlight, QColor("#2E343D"));
	pal.setColor(QPalette::Mid, QColor("#262B33"));
	pal.setColor(QPalette::Dark, c.window);
	pal.setColor(QPalette::Shadow, Qt::black);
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
		"QScrollBar::handle:vertical:hover { background: #5A626E }\n"
		"QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0 }\n"
		"QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent }\n";
	app->setStyleSheet(sheet);
}

}

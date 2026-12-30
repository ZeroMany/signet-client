#include "phoneicons.h"

#include <QColor>
#include <QHash>
#include <QPainter>
#include <QStringList>
#include <QSvgRenderer>

namespace {

// A line icon on a 24 x 24 grid, drawn with the given stroke width in the
// one color it is asked for.
struct Icon {
	const char *markup;
	qreal stroke;
};

// A picture with its own size and several colors: %1, %2, ... are
// replaced by the colors in the order they are given.
struct Picture {
	const char *markup;
	int width;
	int height;
	int colors;
};

const QHash<QString, Icon> &icons()
{
	static QHash<QString, Icon> s;
	if (s.isEmpty()) {
		s.insert("user", {"<circle cx='12' cy='8' r='4'/><path d='M4 21a8 8 0 0 1 16 0'/>", 1.9});
		s.insert("check", {"<path d='M5 12.5l4.5 4.5L19 7.5'/>", 2.4});
		// A hand tapping a button, with two tap rings above the fingertip:
		// "copy the password" (it needs the Signet's button).
		s.insert("tap", {"<path d='M5.9 6.1a3.6 3.6 0 0 1 7.2 0'/>"
				 "<path d='M3.3 6.1a6.2 6.2 0 0 1 12.4 0' stroke-opacity='0.45'/>"
				 "<g transform='translate(2.6 4.4) scale(0.86)' stroke-width='2.2'>"
				 "<path d='M10 9.5V4a2 2 0 0 0-4 0v10'/>"
				 "<path d='M10 10V9a2 2 0 0 1 4 0v1'/>"
				 "<path d='M14 10a2 2 0 0 1 4 0v1'/>"
				 "<path d='M18 11a2 2 0 1 1 4 0v3a8 8 0 0 1-8 8h-2c-2.8 0-4.5-.9-6-2.3l-3.6-3.6a2 2 0 0 1 2.8-2.8L7 15'/>"
				 "</g>", 1.9});
		s.insert("lock", {"<rect x='5' y='11' width='14' height='10' rx='2.5'/><path d='M8 11V8a4 4 0 0 1 8 0v3'/>", 2});
		s.insert("sliders", {"<path d='M4 7h10M18 7h2M4 17h4M12 17h8'/><circle cx='16' cy='7' r='2.2'/>"
				     "<circle cx='10' cy='17' r='2.2'/>", 1.9});
		s.insert("search", {"<circle cx='11' cy='11' r='7'/><path d='M20 20l-3.5-3.5'/>", 1.9});
		s.insert("close", {"<path d='M6 6l12 12M18 6L6 18'/>", 2.2});
		s.insert("chevron-right", {"<path d='M9 5l7 7-7 7'/>", 2.2});
		s.insert("chevron-left", {"<path d='M15 5l-7 7 7 7'/>", 2});
		s.insert("eye", {"<path d='M2 12s3.6-7 10-7 10 7 10 7-3.6 7-10 7S2 12 2 12z'/><circle cx='12' cy='12' r='3'/>", 1.9});
		s.insert("eye-off", {"<path d='M2 12s3.6-7 10-7 10 7 10 7-3.6 7-10 7S2 12 2 12z'/><circle cx='12' cy='12' r='3'/>"
				     "<path d='M3 3l18 18'/>", 1.9});
		s.insert("alert", {"<circle cx='12' cy='12' r='9'/><path d='M12 7.5v5.5M12 16.5h.01'/>", 2});
		s.insert("mark", {"<path d='M12 7v6M12 17h.01'/>", 2.2});
		s.insert("nfc-off", {"<path d='M8.5 8.5a5 5 0 0 1 0 7M12 6a8.5 8.5 0 0 1 0 12M15.5 3.5a12 12 0 0 1 0 17'/>"
				     "<path d='M3 3l18 18'/>", 1.9});
		s.insert("yubikey", {"<rect x='2' y='8' width='20' height='8' rx='3'/><circle cx='16.5' cy='12' r='1.6'/>", 1.8});
		s.insert("external", {"<path d='M14 4h6v6M20 4l-9 9M18 14v5a1 1 0 0 1-1 1H5a1 1 0 0 1-1-1V7a1 1 0 0 1 1-1h5'/>", 2.2});
		s.insert("copy", {"<rect x='9' y='9' width='12' height='12' rx='2.5'/><path d='M5 15V5.5A2.5 2.5 0 0 1 7.5 3H15'/>", 1.9});
	}
	return s;
}

const QHash<QString, Picture> &pictures()
{
	static QHash<QString, Picture> s;
	if (s.isEmpty()) {
		// The app's icon, in its own colors. The home screen icon is the
		// same drawing: package/res/drawable/icon_foreground.xml.
		s.insert("brand", {"<rect width='100' height='100' rx='23' fill='#28762A'/>"
				   "<rect x='38' y='11' width='24' height='22' rx='3' fill='#CDEBCE'/>"
				   "<rect x='43' y='17' width='4.5' height='6' fill='#28762A'/>"
				   "<rect x='52.5' y='17' width='4.5' height='6' fill='#28762A'/>"
				   "<rect x='26' y='28' width='48' height='61' rx='14' fill='#FFFFFF'/>"
				   "<rect x='37.5' y='35' width='25' height='22' rx='7' fill='#1C5220'/>"
				   "<rect x='44.5' y='40' width='11' height='4.5' rx='2.25' fill='#FFFFFF'/>"
				   "<rect x='45' y='55' width='10' height='28' rx='4' fill='#1C5220'/>"
				   "<circle cx='50' cy='63' r='2' fill='#FFFFFF'/>"
				   "<circle cx='50' cy='70' r='2' fill='#FFFFFF'/>"
				   "<circle cx='50' cy='77' r='2' fill='#FFFFFF'/>", 100, 100, 0});
		// A phone with a Signet on a cable: field, line, window, soft,
		// device, success, accent. The pulse around the Signet's button
		// (210, 88) is drawn by the screen.
		s.insert("plug", {"<rect x='40' y='6' width='80' height='138' rx='14' fill='%1' stroke='%2' stroke-width='2'/>"
				  "<rect x='49' y='20' width='62' height='108' rx='6' fill='%3'/>"
				  "<circle cx='80' cy='13' r='2' fill='%2'/>"
				  "<path d='M80 146 v10 q0 10 10 10 h110 q10 0 10 -10 V134' fill='none' stroke='%4' "
				  "stroke-width='3' stroke-linecap='round'/>"
				  "<rect x='203' y='114' width='14' height='20' rx='2.5' fill='none' stroke='%4' stroke-width='2'/>"
				  "<rect x='190' y='40' width='40' height='76' rx='12' fill='%5'/>"
				  "<circle cx='210' cy='56' r='2.6' fill='%6'/>"
				  "<circle cx='210' cy='88' r='8' fill='%7'/>", 300, 176, 7});
		// A Signet that isn't set up: soft, device, warning.
		s.insert("notsetup", {"<rect x='50' y='8' width='20' height='16' rx='3' fill='none' stroke='%1' stroke-width='2'/>"
				      "<rect x='30' y='24' width='60' height='108' rx='16' fill='%2'/>"
				      "<circle cx='60' cy='46' r='3' fill='%3'/>"
				      "<circle cx='60' cy='92' r='12' fill='%1'/>", 120, 140, 3});
		// The back of a phone with a YubiKey held to it: field, line,
		// accent, device, warning. The outer wave is "nfcwave".
		s.insert("nfc", {"<rect x='70' y='8' width='100' height='148' rx='18' fill='%1' stroke='%2' stroke-width='2'/>"
				 "<rect x='84' y='22' width='30' height='30' rx='9' fill='none' stroke='%2' stroke-width='2'/>"
				 "<path d='M110 82a13 13 0 0 1 20 0' fill='none' stroke='%3' stroke-width='2.5' stroke-linecap='round'/>"
				 "<rect x='100' y='90' width='40' height='62' rx='7' fill='%4'/>"
				 "<circle cx='120' cy='100' r='4' fill='%1'/>"
				 "<circle cx='120' cy='130' r='9' fill='%5'/>", 240, 160, 5});
		s.insert("nfcwave", {"<path d='M104 74a22 22 0 0 1 32 0' fill='none' stroke='%1' stroke-width='2.5' "
				     "stroke-linecap='round'/>", 240, 160, 1});
		// A Signet with its button: soft, device, accent. The pulse
		// around the button (15, 24) is drawn by the screen.
		s.insert("press", {"<rect x='10' y='1' width='10' height='7' rx='1.5' fill='none' stroke='%1' stroke-width='1.6'/>"
				   "<rect x='3' y='8' width='24' height='29' rx='6' fill='%2'/>"
				   "<circle cx='15' cy='24' r='4.6' fill='%3'/>", 30, 38, 3});
	}
	return s;
}

// "C9CED6" or "FFC9CED6" (alpha first, as QML writes colors) to a color.
QColor parseColor(const QString &text)
{
	QColor c("#" + text);
	return c.isValid() ? c : QColor(Qt::magenta);
}

QString svgColor(const QColor &c)
{
	return c.name(QColor::HexRgb);
}

QString svgOpacity(const QColor &c)
{
	return QString::number(c.alphaF(), 'f', 3);
}

}

PhoneIconProvider::PhoneIconProvider() :
	QQuickImageProvider(QQuickImageProvider::Image)
{
}

bool PhoneIconProvider::hasIcon(const QString &name)
{
	return icons().contains(name) || pictures().contains(name);
}

QByteArray PhoneIconProvider::svgFor(const QString &name, const QStringList &colors, QSize *viewBox)
{
	auto icon = icons().constFind(name);
	if (icon != icons().constEnd()) {
		QColor c = parseColor(colors.value(0));
		if (viewBox) {
			*viewBox = QSize(24, 24);
		}
		return QString("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' width='24' height='24' "
			       "fill='none' stroke='%1' stroke-opacity='%2' stroke-width='%3' "
			       "stroke-linecap='round' stroke-linejoin='round'>%4</svg>")
		       .arg(svgColor(c)).arg(svgOpacity(c)).arg(icon->stroke).arg(QString::fromLatin1(icon->markup))
		       .toUtf8();
	}
	auto picture = pictures().constFind(name);
	if (picture != pictures().constEnd()) {
		QString markup = QString::fromLatin1(picture->markup);
		// From the highest number down, so %1 doesn't eat the start of %10.
		for (int i = picture->colors; i >= 1; i--) {
			QColor c = parseColor(colors.value(i - 1));
			QString paint = svgColor(c);
			if (c.alpha() != 255) {
				// SVG 1.1 has no colors with alpha: use an rgba() the
				// renderer understands.
				paint = QString("rgba(%1,%2,%3,%4)").arg(c.red()).arg(c.green()).arg(c.blue()).arg(svgOpacity(c));
			}
			markup.replace(QString("%%1").arg(i), paint);
		}
		if (viewBox) {
			*viewBox = QSize(picture->width, picture->height);
		}
		return QString("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 %1 %2' width='%1' height='%2'>%3</svg>")
		       .arg(picture->width).arg(picture->height).arg(markup).toUtf8();
	}
	return QByteArray();
}

QImage PhoneIconProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
	QStringList parts = id.split('/');
	QString name = parts.takeFirst();
	QSize box;
	QByteArray svg = svgFor(name, parts, &box);
	if (svg.isEmpty() || box.isEmpty()) {
		qWarning("No phone icon called \"%s\"", qPrintable(name));
		QImage none(1, 1, QImage::Format_ARGB32_Premultiplied);
		none.fill(Qt::transparent);
		if (size) {
			*size = none.size();
		}
		return none;
	}
	// The requested size is in real pixels already (QML multiplies it by
	// the screen's scale). Keep the picture's shape.
	QSize out = box;
	if (requestedSize.width() > 0 && requestedSize.height() > 0) {
		out = box.scaled(requestedSize, Qt::KeepAspectRatio);
	} else if (requestedSize.width() > 0) {
		out = QSize(requestedSize.width(), qMax(1, requestedSize.width() * box.height() / box.width()));
	} else if (requestedSize.height() > 0) {
		out = QSize(qMax(1, requestedSize.height() * box.width() / box.height()), requestedSize.height());
	}
	QImage image(out, QImage::Format_ARGB32_Premultiplied);
	image.fill(Qt::transparent);
	QSvgRenderer renderer(svg);
	QPainter p(&image);
	p.setRenderHint(QPainter::Antialiasing);
	renderer.render(&p, QRectF(QPointF(0, 0), QSizeF(out)));
	p.end();
	if (size) {
		*size = out;
	}
	return image;
}

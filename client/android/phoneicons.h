#ifndef PHONEICONS_H
#define PHONEICONS_H

// The phone screens' icons and pictures, drawn from small SVG outlines in
// the colors the screen asks for (so they follow the theme and accent).
//
// In QML:  Image { source: "image://icon/user/C9CED6"; sourceSize: ... }
// The part after the name is one color per "/", written as RRGGBB or
// AARRGGBB, without the "#". Icons take one color; pictures take several
// (see phoneicons.cpp).

#include <QQuickImageProvider>

class PhoneIconProvider : public QQuickImageProvider
{
public:
	PhoneIconProvider();
	QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;

	// True if the name is known (used by the tests).
	static bool hasIcon(const QString &name);
	// The SVG text for a name and its colors, or an empty string.
	static QByteArray svgFor(const QString &name, const QStringList &colors, QSize *viewBox = nullptr);
};

#endif // PHONEICONS_H

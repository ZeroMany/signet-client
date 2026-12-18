#include "messageboxstyle.h"

#include <QAbstractButton>
#include <QApplication>
#include <QEvent>
#include <QIcon>
#include <QLabel>
#include <QLayout>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>

#include "theme.h"

namespace MessageBoxStyle {

static const char *s_iconProperty = "signetMessageIcon";

// The design's icon: a 44px tile tinted with the message's color, and the
// line icon on it.
static QPixmap iconTile(QMessageBox::Icon icon)
{
	const Theme::Palette &c = Theme::colors();
	QString name;
	QColor color;
	switch (icon) {
	case QMessageBox::Critical:
		name = "warning";
		color = c.danger;
		break;
	case QMessageBox::Warning:
		name = "warning";
		color = c.warning;
		break;
	case QMessageBox::Question:
		name = "info";
		color = Theme::accent();
		break;
	case QMessageBox::Information:
	default:
		name = "info";
		color = Theme::accent();
		break;
	}
	int size = Theme::px(44);
	qreal dpr = qApp->devicePixelRatio();
	QPixmap tile(qRound(size * dpr), qRound(size * dpr));
	tile.setDevicePixelRatio(dpr);
	tile.fill(Qt::transparent);
	QPainter p(&tile);
	p.setRenderHint(QPainter::Antialiasing);
	QPainterPath path;
	path.addRoundedRect(QRectF(0.5, 0.5, size - 1, size - 1), Theme::px(12), Theme::px(12));
	p.fillPath(path, Theme::mix(color, c.panel, Theme::isLight() ? 0.12 : 0.18));
	QPixmap glyph = Theme::pixmap(name, color, 22);
	QSizeF glyphSize = QSizeF(glyph.size()) / glyph.devicePixelRatio();
	p.drawPixmap(QPointF((size - glyphSize.width()) / 2, (size - glyphSize.height()) / 2), glyph);
	return tile;
}

void apply(QMessageBox *box)
{
	QVariant stored = box->property(s_iconProperty);
	QMessageBox::Icon icon;
	if (stored.isValid()) {
		icon = static_cast<QMessageBox::Icon>(stored.toInt());
	} else {
		icon = box->icon();
		box->setProperty(s_iconProperty, static_cast<int>(icon));
	}
	if (icon != QMessageBox::NoIcon) {
		box->setIconPixmap(iconTile(icon));
	}

	if (box->layout()) {
		box->layout()->setContentsMargins(Theme::px(24), Theme::px(22), Theme::px(24), Theme::px(18));
		box->layout()->setSpacing(Theme::px(14));
	}

	// "A short line\n\nMore about it": the short line becomes the title
	// and the rest the text under it, like the boxes that set both.
	if (box->informativeText().isEmpty() && box->textFormat() != Qt::RichText) {
		QString all = box->text();
		int split = all.indexOf("\n\n");
		if (split > 0 && split <= 90 && !all.left(split).contains('\n')) {
			box->setText(all.left(split));
			box->setInformativeText(all.mid(split + 2).trimmed());
		}
	}

	// With a second paragraph under it, the first line reads as a title.
	QLabel *text = box->findChild<QLabel *>("qt_msgbox_label");
	if (text) {
		bool title = !box->informativeText().isEmpty();
		Theme::styleLabel(text, title ? 15 : 14, title ? 700 : 400, Theme::colors().text);
	}
	QLabel *info = box->findChild<QLabel *>("qt_msgbox_informativelabel");
	if (info) {
		Theme::styleLabel(info, 13, 400, Theme::colors().textSoft);
	}
	for (QAbstractButton *b : box->buttons()) {
		// No platform icons on the buttons (Fusion adds a tick and a cross).
		b->setIcon(QIcon());
		b->setCursor(Qt::PointingHandCursor);
		// Wide enough for its text in the app's button style, which
		// the box doesn't count when it lays the buttons out.
		b->ensurePolished();
		b->setMinimumWidth(b->sizeHint().width());
	}
}

class Watcher : public QObject
{
public:
	explicit Watcher(QObject *parent) : QObject(parent) {}
protected:
	bool eventFilter(QObject *obj, QEvent *event) override
	{
		if (event->type() == QEvent::Show) {
			if (QMessageBox *box = qobject_cast<QMessageBox *>(obj)) {
				apply(box);
			}
		}
		return QObject::eventFilter(obj, event);
	}
};

void install(QApplication *app)
{
	static Watcher *watcher = nullptr;
	if (watcher) {
		return;
	}
	watcher = new Watcher(app);
	app->installEventFilter(watcher);
	// A box that's open when the theme changes takes the new colors.
	QObject::connect(Theme::Notifier::get(), &Theme::Notifier::changed, watcher, []() {
		for (QWidget *w : QApplication::topLevelWidgets()) {
			if (QMessageBox *box = qobject_cast<QMessageBox *>(w)) {
				if (box->isVisible()) {
					apply(box);
				}
			}
		}
	});
}

}

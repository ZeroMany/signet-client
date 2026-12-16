#include "entryform.h"

#include "entryiconprovider.h"
#include "entrylist.h"
#include "pagewidgets.h"
#include "theme.h"
#include "themebutton.h"

#include <QBoxLayout>
#include <QDialog>
#include <QGuiApplication>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QScreen>
#include <QShortcut>

using namespace PageUi;

namespace EntryForm {

void styleInput(QWidget *w, int fontPx)
{
	const Theme::Palette &c = Theme::colors();
	QColor accent = Theme::accent();
	QString focus = Theme::mix(accent, c.field, 0.7).name();
	w->setStyleSheet(QString("QLineEdit, QPlainTextEdit { background: %1; border: 1px solid %2; border-radius: %3px; "
				 "color: %4; font-size: %5px; selection-background-color: %6; selection-color: %7 } "
				 "QLineEdit { padding: 0 %8px } "
				 "QPlainTextEdit { padding: %9px %10px } "
				 "QLineEdit:focus, QPlainTextEdit:focus { border: 1px solid %11 } "
				 "QLineEdit:disabled, QPlainTextEdit:disabled { color: %12 }")
			 .arg(c.field.name()).arg(c.midlight.name()).arg(Theme::px(11))
			 .arg(c.text.name()).arg(Theme::px(fontPx))
			 .arg(accent.name()).arg(c.onAccent.name())
			 .arg(Theme::px(12)).arg(Theme::px(8)).arg(Theme::px(10)).arg(focus)
			 .arg(c.disabled.name()));
}

QLineEdit *makeInput(const QString &accessibleName, int height)
{
	QLineEdit *e = new QLineEdit();
	e->setFrame(false);
	e->setFixedHeight(Theme::px(height));
	e->setAccessibleName(accessibleName);
	return e;
}

QLabel *fieldLabel(const QString &text, QWidget *buddy)
{
	QLabel *l = makeLabel(text, 13, 600, Theme::colors().buttonText, false);
	l->setBuddy(buddy);
	return l;
}

EntryIconProvider &icons()
{
	static EntryIconProvider *provider = nullptr;
	if (!provider) {
		provider = new EntryIconProvider();
		QObject::connect(IconPackNotifier::get(), &IconPackNotifier::changed, []() {
			provider->reload();
		});
	}
	return *provider;
}

IconTile::IconTile(const QString &emptyIcon, QWidget *parent) :
	QWidget(parent),
	m_emptyIcon(emptyIcon)
{
	setFixedSize(Theme::px(52), Theme::px(52));
}

void IconTile::set(const QString &name, const QIcon &icon)
{
	m_name = name;
	m_icon = icon;
	update();
}

void IconTile::paintEvent(QPaintEvent *)
{
	const Theme::Palette &c = Theme::colors();
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	QRectF r(rect());
	qreal radius = Theme::px(14);
	p.setPen(Qt::NoPen);
	auto drawCentered = [&](const QPixmap &pm) {
		QSize ps = pm.size() / pm.devicePixelRatio();
		p.drawPixmap(QRect((width() - ps.width()) / 2, (height() - ps.height()) / 2, ps.width(), ps.height()), pm);
	};
	if (!m_icon.isNull()) {
		p.setBrush(c.iconTile);
		p.drawRoundedRect(r, radius, radius);
		if (c.iconTileBorder.alpha()) {
			p.setBrush(Qt::NoBrush);
			p.setPen(QPen(c.iconTileBorder, 1));
			p.drawRoundedRect(r.adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);
		}
		int s = Theme::px(34);
		drawCentered(m_icon.pixmap(QSize(s, s)));
		return;
	}
	QString title = m_name.trimmed();
	if (title.isEmpty()) {
		// A new entry with no name yet: a plain tile.
		p.setBrush(c.softFill);
		p.drawRoundedRect(r, radius, radius);
		p.setBrush(Qt::NoBrush);
		p.setPen(QPen(c.softBorder, 1));
		p.drawRoundedRect(r.adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);
		drawCentered(Theme::pixmap(m_emptyIcon, c.textSoft, 22));
		return;
	}
	QString letter = "?";
	for (QChar ch : title) {
		if (ch.isLetterOrNumber()) {
			letter = ch.toUpper();
			break;
		}
	}
	p.setBrush(EntryList::letterColor(title));
	p.drawRoundedRect(r, radius, radius);
	p.setFont(Theme::font(22, QFont::Bold));
	p.setPen(QColor("#0E1013"));
	p.drawText(rect(), Qt::AlignCenter, letter);
}

FormArea::FormArea(QWidget *parent) : QScrollArea(parent)
{
	setFrameShape(QFrame::NoFrame);
	setWidgetResizable(true);
	setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	setStyleSheet("QScrollArea { background: transparent; border: none; }");
	viewport()->setAutoFillBackground(false);
}

QWidget *makeHeader(IconTile *tile, QLabel *title, const QString &subtitle)
{
	QWidget *head = new QWidget();
	QHBoxLayout *hl = new QHBoxLayout(head);
	hl->setContentsMargins(Theme::px(24), Theme::px(24), Theme::px(24), Theme::px(4));
	hl->setSpacing(Theme::px(16));
	hl->addWidget(tile, 0, Qt::AlignVCenter);
	QVBoxLayout *words = new QVBoxLayout();
	words->setSpacing(Theme::px(3));
	words->addWidget(title);
	words->addWidget(makeLabel(subtitle, 13, 400, Theme::colors().textSoft));
	hl->addLayout(words, 1);
	return head;
}

Footer makeFooter(QDialog *dialog, const QString &oversizedText)
{
	const Theme::Palette &c = Theme::colors();
	Footer f;
	f.widget = new SettingRow(true, true);
	QVBoxLayout *fl = new QVBoxLayout(f.widget);
	fl->setContentsMargins(Theme::px(24), Theme::px(16), Theme::px(24), Theme::px(16));
	fl->setSpacing(Theme::px(10));
	f.oversized = makeLabel(oversizedText, 13, 600, c.danger);
	fl->addWidget(f.oversized);
	QHBoxLayout *buttons = new QHBoxLayout();
	buttons->setSpacing(Theme::px(12));
	buttons->addWidget(iconLabel("device", c.textSoft, 18), 0, Qt::AlignVCenter);
	buttons->addWidget(makeLabel("Saving writes to your Signet. You\u2019ll press its button once to confirm.",
				     13, 400, c.textSoft), 1);
	f.cancel = new ThemeButton("Cancel", ThemeButton::Outline);
	f.cancel->setMetrics(40, 10, 14, 16);
	buttons->addWidget(f.cancel);
	f.save = new ThemeButton("Save", ThemeButton::Primary);
	f.save->setMetrics(40, 10, 14, 20);
	f.save->setToolTip("Save (" + Theme::keyText(QKeySequence(Qt::CTRL | Qt::Key_S)) + ")");
	buttons->addWidget(f.save);
	fl->addLayout(buttons);

	QObject::connect(f.cancel, SIGNAL(clicked()), dialog, SLOT(reject()));
	QShortcut *shortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_S), dialog);
	ThemeButton *save = f.save;
	QObject::connect(shortcut, &QShortcut::activated, save, [save]() {
		if (save->isEnabled()) {
			save->click();
		}
	});
	return f;
}

void sizeDialog(QDialog *dialog, int width, int height, int minHeight)
{
	QWidget *parent = dialog->parentWidget();
	QScreen *screen = parent ? QGuiApplication::screenAt(parent->window()->geometry().center()) : nullptr;
	if (!screen) {
		screen = QGuiApplication::primaryScreen();
	}
	int maxH = screen ? screen->availableGeometry().height() - Theme::px(80) : Theme::px(height);
	dialog->setMinimumSize(Theme::px(560), qMin(Theme::px(minHeight), maxH));
	dialog->resize(Theme::px(width), qMin(Theme::px(height), maxH));
}

}

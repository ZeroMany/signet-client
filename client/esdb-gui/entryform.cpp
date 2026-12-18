#include "entryform.h"

#include "entryiconprovider.h"
#include "entrylist.h"
#include "pagewidgets.h"
#include "paneldialog.h"
#include "theme.h"
#include "themebutton.h"

#include <QBoxLayout>
#include <QDialog>
#include <QKeyEvent>
#include <QMenu>
#include <QGuiApplication>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QScreen>
#include <QShortcut>

#include <algorithm>

using namespace PageUi;

namespace EntryForm {

void styleInput(QWidget *w, int fontPx)
{
	const Theme::Palette &c = Theme::colors();
	QColor accent = Theme::accent();
	QString focus = Theme::mix(accent, c.field, 0.7).name();
	w->setStyleSheet(QString("QLineEdit, QPlainTextEdit, QTextEdit, QSpinBox { background: %1; border: 1px solid %2; "
				 "border-radius: %3px; color: %4; font-size: %5px; selection-background-color: %6; "
				 "selection-color: %7 } "
				 "QLineEdit, QSpinBox { padding: 0 %8px } "
				 "QPlainTextEdit, QTextEdit { padding: %9px %10px } "
				 "QLineEdit:focus, QPlainTextEdit:focus, QTextEdit:focus, QSpinBox:focus { border: 1px solid %11 } "
				 "QLineEdit:disabled, QPlainTextEdit:disabled, QTextEdit:disabled, QSpinBox:disabled { color: %12 }")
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

// ---- MenuBox ----

MenuBox::MenuBox(QWidget *parent) :
	QAbstractButton(parent),
	m_hover(false)
{
	setFocusPolicy(Qt::StrongFocus);
	setCursor(Qt::PointingHandCursor);
	setFixedHeight(Theme::px(44));
	setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	connect(this, &QAbstractButton::clicked, this, [this]() {
		openMenu();
	});
}

QSize MenuBox::sizeHint() const
{
	return QSize(Theme::px(200), Theme::px(44));
}

void MenuBox::paintEvent(QPaintEvent *)
{
	const Theme::Palette &c = Theme::colors();
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	QColor border = c.midlight;
	if (hasFocus()) {
		border = Theme::mix(Theme::accent(), c.field, 0.7);
	} else if (m_hover) {
		border = c.buttonBorder;
	}
	p.setPen(QPen(border, 1));
	p.setBrush(c.field);
	qreal radius = Theme::px(11);
	p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);
	QFont f = Theme::font(15);
	p.setFont(f);
	p.setPen(showsPlaceholder() ? c.textSoft : c.text);
	int chevron = Theme::px(16);
	QRect text = rect().adjusted(Theme::px(13), 0, -Theme::px(13) - chevron - Theme::px(6), 0);
	p.drawText(text, Qt::AlignLeft | Qt::AlignVCenter, QFontMetrics(f).elidedText(shownText(), Qt::ElideRight, text.width()));
	p.drawPixmap(QPointF(width() - Theme::px(13) - chevron, (height() - chevron) / 2.0),
		     Theme::pixmap("chevron", c.textSoft, 16));
}

void MenuBox::keyPressEvent(QKeyEvent *event)
{
	if (event->key() == Qt::Key_Down || event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
		openMenu();
		return;
	}
	QAbstractButton::keyPressEvent(event);
}

void MenuBox::enterEvent(QEnterEvent *event)
{
	m_hover = true;
	update();
	QAbstractButton::enterEvent(event);
}

void MenuBox::leaveEvent(QEvent *event)
{
	m_hover = false;
	update();
	QAbstractButton::leaveEvent(event);
}

QAction *MenuBox::execMenu(QMenu &menu, QAction *current)
{
	menu.setMinimumWidth(width());
	if (current) {
		menu.setActiveAction(current);
	}
	return menu.exec(mapToGlobal(QPoint(0, height() + Theme::px(4))));
}

// ---- FolderPicker ----

FolderPicker::FolderPicker(const QStringList &folders, QWidget *parent) :
	MenuBox(parent),
	m_folders(folders)
{
	m_folders.removeAll(QString());
	m_folders.removeDuplicates();
	setAccessibleName("Folder: No folder");
}

void FolderPicker::setFolder(const QString &folder)
{
	m_folder = folder;
	if (!folder.isEmpty() && !m_folders.contains(folder)) {
		m_folders.append(folder);
	}
	setAccessibleName("Folder: " + shownText());
	update();
}

QString FolderPicker::shownText() const
{
	return m_folder.isEmpty() ? QString("No folder") : m_folder;
}

bool FolderPicker::showsPlaceholder() const
{
	return m_folder.isEmpty();
}

void FolderPicker::pick(const QString &folder)
{
	if (folder == m_folder) {
		return;
	}
	setFolder(folder);
	emit folderChanged();
}

void FolderPicker::openMenu()
{
	QMenu menu(this);
	QAction *current = nullptr;
	QStringList sorted = m_folders;
	std::sort(sorted.begin(), sorted.end(), [](const QString &a, const QString &b) {
		return a.compare(b, Qt::CaseInsensitive) < 0;
	});
	for (const QString &f : sorted) {
		QAction *a = menu.addAction(f);
		a->setData(f);
		a->setCheckable(true);
		a->setChecked(f == m_folder);
		if (f == m_folder) {
			current = a;
		}
	}
	if (!sorted.isEmpty()) {
		menu.addSeparator();
	}
	QAction *none = menu.addAction("No folder");
	none->setData(QString());
	none->setCheckable(true);
	none->setChecked(m_folder.isEmpty());
	if (m_folder.isEmpty()) {
		current = none;
	}
	QAction *create = menu.addAction("New folder\u2026");
	QAction *chosen = execMenu(menu, current);
	if (!chosen) {
		return;
	}
	if (chosen == create) {
		PanelDialog dialog("New folder", "folder", "The entry goes in it once you save.", this);
		QLineEdit *edit = dialog.addInput("Folder name");
		dialog.setPrimary("Create folder");
		dialog.primaryButton()->setEnabled(false);
		dialog.finish(460, 280, 260);
		ThemeButton *create = dialog.primaryButton();
		connect(edit, &QLineEdit::textChanged, create, [create](const QString &text) {
			create->setEnabled(!text.trimmed().isEmpty());
		});
		connect(edit, &QLineEdit::returnPressed, &dialog, [&dialog, edit]() {
			if (!edit->text().trimmed().isEmpty()) {
				dialog.accept();
			}
		});
		connect(create, SIGNAL(clicked()), &dialog, SLOT(accept()));
		edit->setFocus();
		if (dialog.exec() == QDialog::Accepted) {
			QString name = edit->text().trimmed();
			if (!name.isEmpty()) {
				pick(name);
			}
		}
		return;
	}
	pick(chosen->data().toString());
}

// ---- ChoiceBox ----

ChoiceBox::ChoiceBox(const QString &accessibleName, QWidget *parent) :
	MenuBox(parent),
	m_name(accessibleName),
	m_current(-1)
{
	updateName();
}

void ChoiceBox::addChoice(const QString &text, const QString &data)
{
	m_choices.append(qMakePair(text, data));
	if (m_current < 0) {
		m_current = 0;
	}
	updateName();
	update();
}

QString ChoiceBox::currentData() const
{
	return m_current >= 0 ? m_choices.at(m_current).second : QString();
}

void ChoiceBox::setCurrentData(const QString &data)
{
	int found = m_choices.isEmpty() ? -1 : 0;
	for (int i = 0; i < m_choices.size(); i++) {
		if (!m_choices.at(i).second.compare(data, Qt::CaseInsensitive)) {
			found = i;
			break;
		}
	}
	m_current = found;
	updateName();
	update();
}

QString ChoiceBox::shownText() const
{
	return m_current >= 0 ? m_choices.at(m_current).first : QString();
}

void ChoiceBox::updateName()
{
	setAccessibleName(m_name + ": " + shownText());
}

void ChoiceBox::openMenu()
{
	QMenu menu(this);
	QAction *current = nullptr;
	for (int i = 0; i < m_choices.size(); i++) {
		QAction *a = menu.addAction(m_choices.at(i).first);
		a->setData(i);
		a->setCheckable(true);
		a->setChecked(i == m_current);
		if (i == m_current) {
			current = a;
		}
	}
	QAction *chosen = execMenu(menu, current);
	if (!chosen) {
		return;
	}
	int i = chosen->data().toInt();
	if (i != m_current) {
		m_current = i;
		updateName();
		update();
		emit choiceChanged();
	}
}

ThemeButton *iconButton(const QString &icon, const QString &tip)
{
	ThemeButton *b = new ThemeButton(QString(), ThemeButton::Plain);
	b->setIconName(icon);
	b->setMetrics(34, 9, 13, 0);
	b->setFixedWidth(Theme::px(34));
	b->setToolTip(tip);
	b->setAccessibleName(tip);
	return b;
}

// ---- FormArea ----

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

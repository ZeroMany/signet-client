#include "editaccount.h"

#include "account.h"
#include "entryiconprovider.h"
#include "entrylist.h"
#include "pagewidgets.h"
#include "passwordedit.h"
#include "safeactions.h"
#include "theme.h"
#include "themebutton.h"
#include "unlockpage.h"

extern "C" {
#include "signetdev/host/signetdev.h"
};

#include <QApplication>
#include <QBoxLayout>
#include <QFocusEvent>
#include <QFontInfo>
#include <QGridLayout>
#include <QInputDialog>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPainter>
#include <QPlainTextEdit>
#include <QRegularExpressionValidator>
#include <QScreen>
#include <QScrollArea>
#include <QShortcut>
#include <QSpinBox>
#include <QWheelEvent>

#include <algorithm>

using namespace PageUi;

namespace EditAccountUi {

// The text boxes: 44 high, rounded, on the field color.
static void styleInput(QWidget *w, int fontPx = 15)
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

static QLineEdit *makeInput(const QString &accessibleName, int height = 44)
{
	QLineEdit *e = new QLineEdit();
	e->setFrame(false);
	e->setFixedHeight(Theme::px(height));
	e->setAccessibleName(accessibleName);
	return e;
}

static QLabel *fieldLabel(const QString &text, QWidget *buddy)
{
	QLabel *l = makeLabel(text, 13, 600, Theme::colors().buttonText, false);
	l->setBuddy(buddy);
	return l;
}

// Picks an entry's icon the way the list does, for the tile at the top.
static EntryIconProvider &icons()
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

// The entry's icon, or its first letter on a colored tile.
class IconTile : public QWidget
{
public:
	explicit IconTile(QWidget *parent = nullptr) : QWidget(parent)
	{
		setFixedSize(Theme::px(52), Theme::px(52));
	}
	void set(const QString &name, const QIcon &icon)
	{
		m_name = name;
		m_icon = icon;
		update();
	}
protected:
	void paintEvent(QPaintEvent *) override
	{
		const Theme::Palette &c = Theme::colors();
		QPainter p(this);
		p.setRenderHint(QPainter::Antialiasing);
		QRectF r(rect());
		qreal radius = Theme::px(14);
		p.setPen(Qt::NoPen);
		if (!m_icon.isNull()) {
			p.setBrush(c.iconTile);
			p.drawRoundedRect(r, radius, radius);
			if (c.iconTileBorder.alpha()) {
				p.setBrush(Qt::NoBrush);
				p.setPen(QPen(c.iconTileBorder, 1));
				p.drawRoundedRect(r.adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);
			}
			int s = Theme::px(34);
			QPixmap pm = m_icon.pixmap(QSize(s, s));
			QSize ps = pm.size() / pm.devicePixelRatio();
			p.drawPixmap(QRect((width() - ps.width()) / 2, (height() - ps.height()) / 2, ps.width(), ps.height()), pm);
			return;
		}
		QString title = m_name.trimmed();
		if (title.isEmpty()) {
			// A new account with no name yet: a plain tile with a person.
			p.setBrush(c.softFill);
			p.drawRoundedRect(r, radius, radius);
			p.setBrush(Qt::NoBrush);
			p.setPen(QPen(c.softBorder, 1));
			p.drawRoundedRect(r.adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);
			QPixmap pm = Theme::pixmap("user", c.textSoft, 22);
			QSize ps = pm.size() / pm.devicePixelRatio();
			p.drawPixmap(QRect((width() - ps.width()) / 2, (height() - ps.height()) / 2, ps.width(), ps.height()), pm);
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
private:
	QString m_name;
	QIcon m_icon;
};

// The folder: looks like a text box, and opens a menu of the folders.
class FolderPicker : public QAbstractButton
{
	Q_OBJECT
public:
	explicit FolderPicker(const QStringList &folders, QWidget *parent = nullptr) :
		QAbstractButton(parent),
		m_folders(folders),
		m_hover(false)
	{
		m_folders.removeAll(QString());
		m_folders.removeDuplicates();
		setFocusPolicy(Qt::StrongFocus);
		setCursor(Qt::PointingHandCursor);
		setFixedHeight(Theme::px(44));
		setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
		connect(this, &QAbstractButton::clicked, this, &FolderPicker::openMenu);
		updateName();
	}
	QString folder() const
	{
		return m_folder;
	}
	void setFolder(const QString &folder)
	{
		m_folder = folder;
		if (!folder.isEmpty() && !m_folders.contains(folder)) {
			m_folders.append(folder);
		}
		updateName();
		update();
	}
	QSize sizeHint() const override
	{
		return QSize(Theme::px(200), Theme::px(44));
	}
signals:
	void folderChanged();
protected:
	void paintEvent(QPaintEvent *) override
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
		p.setPen(m_folder.isEmpty() ? c.textSoft : c.text);
		int chevron = Theme::px(16);
		QRect text = rect().adjusted(Theme::px(13), 0, -Theme::px(13) - chevron - Theme::px(6), 0);
		p.drawText(text, Qt::AlignLeft | Qt::AlignVCenter,
			   QFontMetrics(f).elidedText(m_folder.isEmpty() ? QString("No folder") : m_folder, Qt::ElideRight,
						      text.width()));
		p.drawPixmap(QPointF(width() - Theme::px(13) - chevron, (height() - chevron) / 2.0),
			     Theme::pixmap("chevron", c.textSoft, 16));
	}
	void keyPressEvent(QKeyEvent *event) override
	{
		if (event->key() == Qt::Key_Down || event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
			openMenu();
			return;
		}
		QAbstractButton::keyPressEvent(event);
	}
	void enterEvent(QEvent *event) override
	{
		m_hover = true;
		update();
		QAbstractButton::enterEvent(event);
	}
	void leaveEvent(QEvent *event) override
	{
		m_hover = false;
		update();
		QAbstractButton::leaveEvent(event);
	}
private:
	QStringList m_folders;
	QString m_folder;
	bool m_hover;

	void updateName()
	{
		setAccessibleName("Folder: " + (m_folder.isEmpty() ? QString("No folder") : m_folder));
	}
	void pick(const QString &folder)
	{
		if (folder == m_folder) {
			return;
		}
		setFolder(folder);
		emit folderChanged();
	}
	void openMenu()
	{
		QMenu menu(this);
		menu.setMinimumWidth(width());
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
		if (current) {
			menu.setActiveAction(current);
		}
		QAction *chosen = menu.exec(mapToGlobal(QPoint(0, height() + Theme::px(4))));
		if (!chosen) {
			return;
		}
		if (chosen == create) {
			bool ok = false;
			QString name = QInputDialog::getText(this, "New folder", "Folder name", QLineEdit::Normal,
							     QString(), &ok).trimmed();
			if (ok && !name.isEmpty()) {
				pick(name);
			}
			return;
		}
		pick(chosen->data().toString());
	}
};

// The password box: the password, Show or Hide, and Generate.
class PasswordBox : public QWidget
{
public:
	explicit PasswordBox(QWidget *parent = nullptr) : QWidget(parent)
	{
		setFixedHeight(Theme::px(44));
		QHBoxLayout *l = new QHBoxLayout(this);
		l->setContentsMargins(Theme::px(13), 0, Theme::px(5), 0);
		l->setSpacing(Theme::px(4));
		edit = new QLineEdit();
		edit->setFrame(false);
		edit->setEchoMode(QLineEdit::Password);
		edit->setAccessibleName("Password");
		edit->installEventFilter(this);
		l->addWidget(edit, 1);
		show = new ThemeButton(QString(), ThemeButton::Plain);
		show->setIconName("eye");
		show->setMetrics(34, 9, 13, 0);
		show->setFixedWidth(Theme::px(34));
		show->setToolTip("Show password");
		show->setAccessibleName("Show password");
		l->addWidget(show);
		generate = new ThemeButton("Generate", ThemeButton::Soft);
		generate->setIconName("generate");
		generate->setMetrics(34, 9, 13, 11);
		l->addWidget(generate);
		QObject::connect(show, &QAbstractButton::clicked, this, [this]() { setShown(edit->echoMode() == QLineEdit::Password); });
		restyle();
	}
	void setShown(bool shown)
	{
		edit->setEchoMode(shown ? QLineEdit::Normal : QLineEdit::Password);
		show->setIconName(shown ? "eyeOff" : "eye");
		QString text = shown ? "Hide password" : "Show password";
		show->setToolTip(text);
		show->setAccessibleName(text);
	}
	void restyle()
	{
		const Theme::Palette &c = Theme::colors();
		QFont mono("monospace");
		mono.setStyleHint(QFont::Monospace);
		edit->setStyleSheet(QString("QLineEdit { background: transparent; border: none; padding: 0; color: %1; "
					    "font-size: %2px; font-family: \"%3\"; selection-background-color: %4; "
					    "selection-color: %5 }")
				    .arg(c.text.name()).arg(Theme::px(15)).arg(QFontInfo(mono).family())
				    .arg(Theme::accent().name()).arg(c.onAccent.name()));
		update();
	}
	QLineEdit *edit;
	ThemeButton *show;
	ThemeButton *generate;
protected:
	void paintEvent(QPaintEvent *) override
	{
		const Theme::Palette &c = Theme::colors();
		QPainter p(this);
		p.setRenderHint(QPainter::Antialiasing);
		QColor border = edit->hasFocus() ? Theme::mix(Theme::accent(), c.field, 0.7) : c.midlight;
		p.setPen(QPen(border, 1));
		p.setBrush(c.field);
		qreal radius = Theme::px(11);
		p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);
	}
	bool eventFilter(QObject *watched, QEvent *event) override
	{
		if (watched == edit && (event->type() == QEvent::FocusIn || event->type() == QEvent::FocusOut)) {
			update();
		}
		return QWidget::eventFilter(watched, event);
	}
};

// Four bars that fill up as the password gets stronger.
class StrengthMeter : public QWidget
{
public:
	explicit StrengthMeter(QWidget *parent = nullptr) : QWidget(parent), m_score(0)
	{
		setFixedSize(Theme::px(132), Theme::px(5));
	}
	void set(int score, const QColor &color)
	{
		m_score = score;
		m_color = color;
		update();
	}
protected:
	void paintEvent(QPaintEvent *) override
	{
		QPainter p(this);
		p.setRenderHint(QPainter::Antialiasing);
		p.setPen(Qt::NoPen);
		qreal gap = Theme::px(4);
		qreal w = (width() - 3 * gap) / 4.0;
		for (int i = 0; i < 4; i++) {
			p.setBrush(i < m_score ? m_color : Theme::colors().midlight);
			p.drawRoundedRect(QRectF(i * (w + gap), 0, w, height()), height() / 2.0, height() / 2.0);
		}
	}
private:
	int m_score;
	QColor m_color;
};

// "Secret": the field stays hidden, like a password.
class SecretPill : public QAbstractButton
{
public:
	explicit SecretPill(QWidget *parent = nullptr) : QAbstractButton(parent), m_hover(false)
	{
		setCheckable(true);
		setText("Secret");
		setCursor(Qt::PointingHandCursor);
		setFocusPolicy(Qt::StrongFocus);
		setToolTip("A secret field stays hidden, like a password");
		setAccessibleName("Secret");
		QFontMetrics fm(Theme::font(12, QFont::DemiBold));
		setFixedSize(Theme::px(10) * 2 + Theme::px(12) + Theme::px(6) + fm.horizontalAdvance(text()) + 2, Theme::px(28));
	}
protected:
	void paintEvent(QPaintEvent *) override
	{
		const Theme::Palette &c = Theme::colors();
		QColor accent = Theme::accent();
		QPainter p(this);
		p.setRenderHint(QPainter::Antialiasing);
		QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
		QColor ink = isChecked() ? accent : c.textSoft;
		if (isChecked()) {
			p.setPen(hasFocus() ? QPen(accent, 2) : Qt::NoPen);
			p.setBrush(Theme::mix(accent, c.panel, m_hover ? 0.22 : 0.15));
		} else {
			p.setPen(QPen(hasFocus() ? accent : (m_hover ? c.textSoft : c.buttonBorder), hasFocus() ? 2 : 1));
			p.setBrush(Qt::NoBrush);
		}
		p.drawRoundedRect(r, r.height() / 2, r.height() / 2);
		int is = Theme::px(12);
		int x = Theme::px(10);
		p.drawPixmap(QPointF(x, (height() - is) / 2.0), Theme::pixmap("lock", ink, 12));
		p.setFont(Theme::font(12, QFont::DemiBold));
		p.setPen(ink);
		p.drawText(QRect(x + is + Theme::px(6), 0, width(), height()), Qt::AlignLeft | Qt::AlignVCenter, text());
	}
	void enterEvent(QEvent *event) override
	{
		m_hover = true;
		update();
		QAbstractButton::enterEvent(event);
	}
	void leaveEvent(QEvent *event) override
	{
		m_hover = false;
		update();
		QAbstractButton::leaveEvent(event);
	}
private:
	bool m_hover;
};

// One extra field: its name, its value, Secret and Remove.
class ExtraFieldRow : public QWidget
{
	Q_OBJECT
public:
	ExtraFieldRow(const QString &name, const QString &type, const QString &value, QWidget *parent = nullptr) :
		QWidget(parent),
		m_lineValue(nullptr),
		m_blockValue(nullptr)
	{
		m_baseType = type.startsWith('.') ? type.mid(1) : type;
		if (m_baseType.isEmpty()) {
			m_baseType = "Text";
		}
		bool block = !m_baseType.compare("text block", Qt::CaseInsensitive);
		QHBoxLayout *l = new QHBoxLayout(this);
		l->setContentsMargins(0, 0, 0, 0);
		l->setSpacing(Theme::px(8));
		m_name = makeInput("Field name", 40);
		m_name->setPlaceholderText("Name, like PIN");
		m_name->setText(name);
		m_name->setFixedWidth(Theme::px(180));
		l->addWidget(m_name, 0, block ? Qt::AlignTop : Qt::Alignment());
		if (block) {
			m_blockValue = new QPlainTextEdit();
			m_blockValue->setPlainText(value);
			m_blockValue->setTabChangesFocus(true);
			m_blockValue->setFixedHeight(Theme::px(64));
			m_blockValue->setAccessibleName(name);
			l->addWidget(m_blockValue, 1);
			connect(m_blockValue, &QPlainTextEdit::textChanged, this, &ExtraFieldRow::edited);
		} else {
			m_lineValue = makeInput(name.isEmpty() ? QString("Value") : name, 40);
			m_lineValue->setText(value);
			if (!m_baseType.compare("integer", Qt::CaseInsensitive)) {
				m_lineValue->setValidator(new QRegularExpressionValidator(QRegularExpression("-?[0-9]*"), m_lineValue));
			}
			l->addWidget(m_lineValue, 1);
			connect(m_lineValue, &QLineEdit::textEdited, this, &ExtraFieldRow::edited);
		}
		m_secret = new SecretPill();
		m_secret->setChecked(type.startsWith('.'));
		l->addWidget(m_secret, 0, block ? Qt::AlignTop : Qt::Alignment());
		ThemeButton *remove = new ThemeButton(QString(), ThemeButton::Plain);
		remove->setIconName("trash");
		remove->setMetrics(34, 9, 13, 0);
		remove->setFixedWidth(Theme::px(34));
		remove->setToolTip("Remove this field");
		remove->setAccessibleName("Remove field");
		l->addWidget(remove, 0, block ? Qt::AlignTop : Qt::Alignment());
		connect(m_name, &QLineEdit::textEdited, this, [this](const QString &text) {
			if (m_lineValue) {
				m_lineValue->setAccessibleName(text.isEmpty() ? QString("Value") : text);
			}
			emit edited();
		});
		connect(m_secret, &QAbstractButton::toggled, this, [this]() {
			updateEcho();
			emit edited();
		});
		connect(remove, &QAbstractButton::clicked, this, [this]() { emit removeRequested(this); });
		updateEcho();
		restyle();
	}
	QString name() const
	{
		return m_name->text().trimmed();
	}
	QString type() const
	{
		return (m_secret->isChecked() ? QString(".") : QString()) + m_baseType;
	}
	QString value() const
	{
		return m_lineValue ? m_lineValue->text() : m_blockValue->toPlainText();
	}
	void focusName()
	{
		m_name->setFocus();
	}
	void restyle()
	{
		styleInput(m_name, 14);
		if (m_lineValue) {
			styleInput(m_lineValue, 14);
		} else {
			styleInput(m_blockValue, 14);
		}
	}
signals:
	void edited();
	void removeRequested(ExtraFieldRow *row);
private:
	QLineEdit *m_name;
	QLineEdit *m_lineValue;
	QPlainTextEdit *m_blockValue;
	SecretPill *m_secret;
	QString m_baseType;

	void updateEcho()
	{
		if (m_lineValue) {
			m_lineValue->setEchoMode(m_secret->isChecked() ? QLineEdit::Password : QLineEdit::Normal);
		}
	}
};

// The length of a generated password: a number box that ignores the
// mouse wheel unless it has focus.
class LengthBox : public QSpinBox
{
public:
	explicit LengthBox(QWidget *parent = nullptr) : QSpinBox(parent)
	{
		setButtonSymbols(QAbstractSpinBox::NoButtons);
		setAlignment(Qt::AlignCenter);
		setFocusPolicy(Qt::StrongFocus);
		setFixedSize(Theme::px(64), Theme::px(32));
		setRange(8, 64);
		setAccessibleName("Length");
	}
protected:
	void wheelEvent(QWheelEvent *event) override
	{
		if (!hasFocus()) {
			event->ignore();
			return;
		}
		QSpinBox::wheelEvent(event);
	}
};

// The generator's options, in a box set into the form.
class OptionsBox : public QWidget
{
public:
	explicit OptionsBox(QWidget *parent = nullptr) : QWidget(parent) {}
protected:
	void paintEvent(QPaintEvent *) override
	{
		QPainter p(this);
		p.setRenderHint(QPainter::Antialiasing);
		p.setPen(Qt::NoPen);
		p.setBrush(Theme::colors().inset);
		p.drawRoundedRect(QRectF(rect()), Theme::px(12), Theme::px(12));
	}
};

// The form scrolls under the fixed title and buttons.
class FormArea : public QScrollArea
{
public:
	explicit FormArea(QWidget *parent = nullptr) : QScrollArea(parent)
	{
		setFrameShape(QFrame::NoFrame);
		setWidgetResizable(true);
		setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		setStyleSheet("QScrollArea { background: transparent; border: none; }");
		viewport()->setAutoFillBackground(false);
	}
};

}

using namespace EditAccountUi;

#include "editaccount.moc"

static const char *const kDefaultSymbols = "!@#$%^&*()";

EditAccount::EditAccount(int id, QString entryName, QStringList groupList, QWidget *parent) :
	EditEntryDialog("Account", id, parent),
	m_acct(nullptr),
	m_groupList(groupList),
	m_randToken(-1)
{
	setup(entryName);
	updateTile();
}

EditAccount::EditAccount(account *acct, QStringList groupList, QWidget *parent) :
	EditEntryDialog("Account", acct, parent),
	m_acct(acct),
	m_groupList(groupList),
	m_savedPassword(acct->password),
	m_savedFields(acct->fields),
	m_randToken(-1)
{
	setup(acct->acctName);
	m_settingFields = true;
	setAccountValues();
	m_settingFields = false;
	updateTile();
}

EditAccount::~EditAccount()
{
}

void EditAccount::setup(QString name)
{
	const Theme::Palette &c = Theme::colors();
	setWindowTitle(isNew() ? "New account" : "Edit account");
	setAttribute(Qt::WA_StyledBackground, false);

	QVBoxLayout *outer = new QVBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);
	outer->setSpacing(0);

	//
	// The title
	//
	QWidget *head = new QWidget();
	QHBoxLayout *hl = new QHBoxLayout(head);
	hl->setContentsMargins(Theme::px(24), Theme::px(24), Theme::px(24), Theme::px(4));
	hl->setSpacing(Theme::px(16));
	m_tile = new IconTile();
	hl->addWidget(m_tile, 0, Qt::AlignVCenter);
	QVBoxLayout *words = new QVBoxLayout();
	words->setSpacing(Theme::px(3));
	m_title = makeLabel(isNew() ? "New account" : "Edit account", 20, 700, c.text, false);
	words->addWidget(m_title);
	words->addWidget(makeLabel("The icon comes from your icon pack and follows the website.", 13, 400, c.textSoft));
	hl->addLayout(words, 1);
	outer->addWidget(head);

	//
	// The form
	//
	FormArea *scroll = new FormArea();
	QWidget *form = new QWidget();
	form->setAutoFillBackground(false);
	QGridLayout *g = new QGridLayout(form);
	g->setContentsMargins(Theme::px(24), Theme::px(20), Theme::px(24), Theme::px(22));
	g->setHorizontalSpacing(Theme::px(16));
	g->setVerticalSpacing(Theme::px(16));
	g->setColumnStretch(0, 1);
	g->setColumnStretch(1, 1);

	auto column = [](QLabel *label, QWidget *field, int gap = 7) {
		QWidget *w = new QWidget();
		QVBoxLayout *l = new QVBoxLayout(w);
		l->setContentsMargins(0, 0, 0, 0);
		l->setSpacing(Theme::px(gap));
		l->addWidget(label);
		l->addWidget(field);
		return w;
	};

	m_accountNameEdit = makeInput("Name");
	m_accountNameEdit->setText(name);
	m_inputs << m_accountNameEdit;
	g->addWidget(column(fieldLabel("Name", m_accountNameEdit), m_accountNameEdit), 0, 0);

	m_folder = new FolderPicker(m_groupList);
	g->addWidget(column(makeLabel("Folder", 13, 600, c.buttonText, false), m_folder), 0, 1);

	m_usernameEdit = makeInput("Username");
	m_inputs << m_usernameEdit;
	g->addWidget(column(fieldLabel("Username", m_usernameEdit), m_usernameEdit), 1, 0);

	m_emailEdit = makeInput("Email");
	m_inputs << m_emailEdit;
	g->addWidget(column(fieldLabel("Email", m_emailEdit), m_emailEdit), 1, 1);

	// Password, its strength and the generator
	QWidget *pw = new QWidget();
	QVBoxLayout *pl = new QVBoxLayout(pw);
	pl->setContentsMargins(0, 0, 0, 0);
	pl->setSpacing(Theme::px(8));
	m_password = new PasswordBox();
	pl->addWidget(fieldLabel("Password", m_password->edit));
	pl->addWidget(m_password);
	QHBoxLayout *strength = new QHBoxLayout();
	strength->setSpacing(Theme::px(12));
	m_meter = new StrengthMeter();
	strength->addWidget(m_meter, 0, Qt::AlignVCenter);
	m_strengthLabel = makeLabel(QString(), 13, 600, c.danger, false);
	strength->addWidget(m_strengthLabel);
	m_strengthDetail = makeLabel(QString(), 13, 400, c.textSoft, false);
	strength->addWidget(m_strengthDetail);
	strength->addStretch(1);
	m_optionsLink = new LinkButton("Generator options");
	strength->addWidget(m_optionsLink);
	pl->addLayout(strength);

	m_options = new OptionsBox();
	QHBoxLayout *ol = new QHBoxLayout(m_options);
	ol->setContentsMargins(Theme::px(14), Theme::px(10), Theme::px(14), Theme::px(10));
	ol->setSpacing(Theme::px(10));
	ol->addWidget(makeLabel("Length", 13, 400, c.buttonText, false));
	m_length = new LengthBox();
	m_length->setValue(20);
	m_inputs << m_length;
	ol->addWidget(m_length);
	ol->addSpacing(Theme::px(10));
	m_symbols = new ToggleSwitch("Symbols");
	m_symbols->setChecked(true);
	ol->addWidget(m_symbols);
	ol->addWidget(makeLabel("Symbols", 13, 400, c.buttonText, false));
	m_symbolSet = makeInput("Symbols to use", 32);
	m_symbolSet->setText(kDefaultSymbols);
	m_symbolSet->setMaximumWidth(Theme::px(170));
	ol->addWidget(m_symbolSet, 1);
	ol->addStretch(0);
	m_options->hide();
	pl->addWidget(m_options);
	g->addWidget(pw, 2, 0, 1, 2);

	m_urlEdit = makeInput("Website");
	m_urlEdit->setPlaceholderText("https://");
	m_inputs << m_urlEdit;
	g->addWidget(column(fieldLabel("Website", m_urlEdit), m_urlEdit), 3, 0, 1, 2);

	m_notesEdit = new QPlainTextEdit();
	m_notesEdit->setTabChangesFocus(true);
	m_notesEdit->setAccessibleName("Notes");
	// About four lines; longer notes scroll.
	m_notesEdit->setFixedHeight(Theme::px(21 * 4 + 22));
	m_inputs << m_notesEdit;
	g->addWidget(column(fieldLabel("Notes", m_notesEdit), m_notesEdit), 4, 0, 1, 2);

	// Extra fields
	QWidget *extra = new QWidget();
	QVBoxLayout *el = new QVBoxLayout(extra);
	el->setContentsMargins(0, Theme::px(4), 0, 0);
	el->setSpacing(Theme::px(10));
	QVBoxLayout *ew = new QVBoxLayout();
	ew->setSpacing(Theme::px(3));
	ew->addWidget(makeLabel("Extra fields", 13, 600, c.buttonText, false));
	ew->addWidget(makeLabel("For anything else, like a PIN or a security answer. A secret field stays hidden, "
				"like a password.", 12, 400, c.textSoft));
	el->addLayout(ew);
	m_extraLayout = new QVBoxLayout();
	m_extraLayout->setSpacing(Theme::px(8));
	el->addLayout(m_extraLayout);
	ThemeButton *add = new ThemeButton("Add a field", ThemeButton::Outline);
	add->setIconName("plus");
	add->setMetrics(36, 10, 13, 12);
	el->addWidget(add, 0, Qt::AlignLeft);
	g->addWidget(extra, 5, 0, 1, 2);
	g->setRowStretch(6, 1);

	scroll->setWidget(form);
	form->setAutoFillBackground(false);
	outer->addWidget(scroll, 1);

	//
	// Save and Cancel
	//
	QWidget *foot = new SettingRow(true, true);
	QVBoxLayout *fl = new QVBoxLayout(foot);
	fl->setContentsMargins(Theme::px(24), Theme::px(16), Theme::px(24), Theme::px(16));
	fl->setSpacing(Theme::px(10));
	m_oversized = makeLabel("This account is too big for the Signet. Shorten or remove something to save it.",
				13, 600, c.danger);
	fl->addWidget(m_oversized);
	QHBoxLayout *buttons = new QHBoxLayout();
	buttons->setSpacing(Theme::px(12));
	buttons->addWidget(iconLabel("device", c.textSoft, 18), 0, Qt::AlignVCenter);
	buttons->addWidget(makeLabel("Saving writes to your Signet. You\u2019ll press its button once to confirm.",
				     13, 400, c.textSoft), 1);
	ThemeButton *cancel = new ThemeButton("Cancel", ThemeButton::Outline);
	cancel->setMetrics(40, 10, 14, 16);
	buttons->addWidget(cancel);
	m_saveButton = new ThemeButton("Save", ThemeButton::Primary);
	m_saveButton->setMetrics(40, 10, 14, 20);
	m_saveButton->setToolTip("Save (" + Theme::keyText(QKeySequence(Qt::CTRL | Qt::Key_S)) + ")");
	buttons->addWidget(m_saveButton);
	fl->addLayout(buttons);
	outer->addWidget(foot);

	EditEntryDialog::setupCustom(m_saveButton, m_oversized);

	//
	// What each part does
	//
	connect(m_accountNameEdit, SIGNAL(textEdited(QString)), this, SLOT(accountNameEdited()));
	connect(m_accountNameEdit, SIGNAL(textEdited(QString)), this, SLOT(entryNameEdited()));
	for (QLineEdit *e : {m_accountNameEdit, m_usernameEdit, m_emailEdit, m_urlEdit, m_password->edit}) {
		connect(e, SIGNAL(textEdited(QString)), this, SLOT(changed()));
	}
	connect(m_urlEdit, &QLineEdit::textEdited, this, [this]() { updateTile(); });
	connect(m_notesEdit, SIGNAL(textChanged()), this, SLOT(changed()));
	connect(m_folder, SIGNAL(folderChanged()), this, SLOT(changed()));
	connect(m_usernameEdit, SIGNAL(editingFinished()), this, SLOT(usernameEditingFinished()));
	connect(m_password->edit, SIGNAL(textChanged(QString)), this, SLOT(updateStrength()));
	connect(m_password->generate, SIGNAL(clicked()), this, SLOT(generate()));
	connect(m_optionsLink, SIGNAL(clicked()), this, SLOT(toggleGeneratorOptions()));
	connect(m_length, SIGNAL(valueChanged(int)), this, SLOT(generatorOptionsChanged()));
	connect(m_symbols, SIGNAL(toggled(bool)), this, SLOT(generatorOptionsChanged()));
	connect(m_symbolSet, SIGNAL(editingFinished()), this, SLOT(generatorOptionsChanged()));
	connect(add, SIGNAL(clicked()), this, SLOT(addExtraField()));
	connect(cancel, SIGNAL(clicked()), this, SLOT(reject()));
	QShortcut *save = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_S), this);
	connect(save, &QShortcut::activated, this, [this]() {
		if (m_saveButton->isEnabled()) {
			m_saveButton->click();
		}
	});
	connect(SignetApplication::get(), SIGNAL(signetdevGetRandBits(signetdevCmdRespInfo,QByteArray)),
		this, SLOT(signetdevGetRandBits(signetdevCmdRespInfo,QByteArray)));
	connect(Theme::Notifier::get(), SIGNAL(changed()), this, SLOT(restyle()));

	restyle();
	updateStrength();

	// The design's width, and as tall as the screen allows.
	QScreen *screen = parentWidget() ? QGuiApplication::screenAt(parentWidget()->window()->geometry().center()) : nullptr;
	if (!screen) {
		screen = QGuiApplication::primaryScreen();
	}
	int maxH = screen ? screen->availableGeometry().height() - Theme::px(80) : Theme::px(900);
	setMinimumSize(Theme::px(560), qMin(Theme::px(520), maxH));
	resize(Theme::px(660), qMin(Theme::px(900), maxH));
	m_accountNameEdit->setFocus();
}

void EditAccount::paintEvent(QPaintEvent *event)
{
	Q_UNUSED(event);
	QPainter p(this);
	p.fillRect(rect(), Theme::colors().panel);
}

void EditAccount::restyle()
{
	for (QWidget *w : m_inputs) {
		if (QSpinBox *box = qobject_cast<QSpinBox *>(w)) {
			styleField(box);
		} else {
			styleInput(w);
		}
	}
	styleField(m_symbolSet);
	m_password->restyle();
	for (ExtraFieldRow *row : m_extraRows) {
		row->restyle();
	}
	updateStrength();
	update();
}

void EditAccount::accountNameEdited()
{
	updateTile();
}

void EditAccount::browseUrl()
{
	SafeActions::openWebsite(m_urlEdit->text(), this);
}

void EditAccount::updateTile()
{
	QString name = m_accountNameEdit->text();
	m_tile->set(name, icons().iconFor(name, m_urlEdit->text()));
}

void EditAccount::changed()
{
	edited();
	updateSaveButton();
}

void EditAccount::updateSaveButton()
{
	// An account needs a name.
	if (m_accountNameEdit->text().trimmed().isEmpty()) {
		m_saveButton->setEnabled(false);
	}
}

void EditAccount::updateStrength()
{
	const Theme::Palette &c = Theme::colors();
	QString pw = m_password->edit->text();
	int classes = 0;
	if (pw.contains(QRegularExpression("[a-z]"))) {
		classes++;
	}
	if (pw.contains(QRegularExpression("[A-Z]"))) {
		classes++;
	}
	if (pw.contains(QRegularExpression("[0-9]"))) {
		classes++;
	}
	if (pw.contains(QRegularExpression("[^A-Za-z0-9]"))) {
		classes++;
	}
	int score = 0;
	if (pw.length() >= 8) {
		score = 1;
	}
	if (pw.length() >= 10 && classes >= 2) {
		score = 2;
	}
	if (pw.length() >= 12 && classes >= 3) {
		score = 3;
	}
	if (pw.length() >= 16 && classes >= 3) {
		score = 4;
	}
	static const char *labels[] = {"Too short", "Weak", "Fair", "Good", "Strong"};
	QColor colors[] = {c.danger, c.danger, c.warning, Theme::accent(), c.success};
	m_meter->set(score, colors[score]);
	if (pw.isEmpty()) {
		m_strengthLabel->setText("No password yet");
		Theme::styleLabel(m_strengthLabel, 13, 600, c.textSoft);
		m_strengthDetail->clear();
		m_meter->setAccessibleName("Password strength: none");
		return;
	}
	m_strengthLabel->setText(labels[score]);
	Theme::styleLabel(m_strengthLabel, 13, 600, colors[score]);
	m_strengthDetail->setText(QString("%1 %2").arg(pw.length()).arg(pw.length() == 1 ? "character" : "characters"));
	m_meter->setAccessibleName(QString("Password strength: ") + labels[score]);
}

void EditAccount::toggleGeneratorOptions()
{
	m_options->setVisible(!m_options->isVisible());
	if (m_options->isVisible()) {
		m_length->setFocus();
	}
}

void EditAccount::generatorOptionsChanged()
{
	m_symbolSet->setEnabled(m_symbols->isChecked());
	// A password that just came from the generator follows its options.
	if (!m_generated.isEmpty() && m_password->edit->text() == m_generated) {
		generate();
	}
}

void EditAccount::generate()
{
	if (m_randToken != -1) {
		return;
	}
	m_password->generate->setEnabled(false);
	m_password->generate->setText("Generating\u2026");
	// Random data from the Signet, mixed with the computer's own.
	::signetdev_get_rand_bits(nullptr, &m_randToken, m_length->value());
}

void EditAccount::signetdevGetRandBits(signetdevCmdRespInfo info, QByteArray block)
{
	if (info.token != m_randToken) {
		return;
	}
	m_randToken = -1;
	m_password->generate->setEnabled(true);
	m_password->generate->setText("Generate");
	if (info.resp_code != OKAY) {
		return;
	}
	QString symbols = m_symbols->isChecked() ? m_symbolSet->text() : QString();
	m_generated = PasswordEdit::makePassword(block, m_length->value(), symbols);
	m_password->edit->setText(m_generated);
	m_password->setShown(true);
	changed();
}

void EditAccount::addExtraField()
{
	ExtraFieldRow *row = addExtraRow(QString(), "Text", QString());
	row->focusName();
	changed();
}

ExtraFieldRow *EditAccount::addExtraRow(const QString &name, const QString &type, const QString &value)
{
	ExtraFieldRow *row = new ExtraFieldRow(name, type, value);
	m_extraLayout->addWidget(row);
	m_extraRows.append(row);
	connect(row, SIGNAL(edited()), this, SLOT(changed()));
	connect(row, &ExtraFieldRow::removeRequested, this, &EditAccount::removeExtraField);
	return row;
}

void EditAccount::removeExtraField(ExtraFieldRow *row)
{
	m_extraRows.removeAll(row);
	m_extraLayout->removeWidget(row);
	row->deleteLater();
	changed();
}

void EditAccount::usernameEditingFinished()
{
	if (m_emailEdit->text().isEmpty() && isEmail(m_usernameEdit->text())) {
		m_emailEdit->setText(m_usernameEdit->text());
		changed();
	}
}

void EditAccount::setAccountValues()
{
	m_accountNameEdit->setText(m_acct->acctName);
	m_usernameEdit->setText(m_acct->userName);
	m_emailEdit->setText(m_acct->email);
	m_password->edit->setText(m_savedPassword);
	m_password->setShown(false);
	m_urlEdit->setText(m_acct->url);
	m_folder->setFolder(m_acct->path);
	for (ExtraFieldRow *row : m_extraRows) {
		m_extraLayout->removeWidget(row);
		row->deleteLater();
	}
	m_extraRows.clear();
	m_notesEdit->clear();
	for (int i = 0; i < m_savedFields.fieldCount(); i++) {
		genericField f = m_savedFields.getField(i);
		if (!f.name.compare("Notes", Qt::CaseInsensitive)) {
			m_notesEdit->setPlainText(f.value);
		} else {
			addExtraRow(f.name, f.type, f.value);
		}
	}
}

QString EditAccount::entryName()
{
	return m_accountNameEdit->text();
}

void EditAccount::applyChanges(esdbEntry *ent)
{
	account *acct = static_cast<account *>(ent);
	acct->acctName = m_accountNameEdit->text();
	acct->userName = m_usernameEdit->text();
	acct->password = m_password->edit->text();
	acct->url = m_urlEdit->text();
	acct->email = m_emailEdit->text();
	acct->path = m_folder->folder();

	// Notes first, as the old editor kept them, then the extra fields in
	// the order shown. A field with no name isn't kept.
	genericFields fields;
	QString notesType = "text block";
	for (int i = 0; i < m_savedFields.fieldCount(); i++) {
		genericField f = m_savedFields.getField(i);
		if (!f.name.compare("Notes", Qt::CaseInsensitive)) {
			notesType = f.type;
		}
	}
	fields.addField(genericField("Notes", notesType, m_notesEdit->toPlainText()));
	for (ExtraFieldRow *row : m_extraRows) {
		if (!row->name().isEmpty() && row->name().compare("Notes", Qt::CaseInsensitive)) {
			fields.addField(genericField(row->name(), row->type(), row->value()));
		}
	}
	acct->fields = fields;
	if (acct == m_acct) {
		m_savedPassword = acct->password;
		m_savedFields = acct->fields;
	}
}

esdbEntry *EditAccount::createEntry(int id)
{
	return new account(id);
}

void EditAccount::undoChanges()
{
	if (m_acct) {
		setAccountValues();
	}
}

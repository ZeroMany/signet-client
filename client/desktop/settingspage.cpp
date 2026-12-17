#include "settingspage.h"

#include "appdirs.h"
#include "devicepage.h"
#include "entryiconprovider.h"
#include "keyboardlayouttester.h"
#include "localsettings.h"
#include "mainwindow.h"
#include "pagewidgets.h"
#include "safeactions.h"
#include "signetapplication.h"
#include "theme.h"
#include "themebutton.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QBoxLayout>
#include <QDir>
#include <QFileDialog>
#include <QGridLayout>
#include <QInputMethod>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QScreen>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTimer>
#include <QWheelEvent>

#include <algorithm>

using namespace PageUi;

namespace {

// One accent color in the row of twelve.
class Swatch : public QAbstractButton
{
public:
	Swatch(const QColor &color, const QString &name, QWidget *parent = nullptr) :
		QAbstractButton(parent),
		m_color(color)
	{
		setCheckable(true);
		setAutoExclusive(true);
		setCursor(Qt::PointingHandCursor);
		setFocusPolicy(Qt::StrongFocus);
		setToolTip(name);
		setAccessibleName(name);
	}
	QColor color() const
	{
		return m_color;
	}
	QSize sizeHint() const override
	{
		return QSize(Theme::px(40) + 4, Theme::px(40) + 4);
	}
protected:
	void paintEvent(QPaintEvent *event) override
	{
		Q_UNUSED(event);
		const Theme::Palette &c = Theme::colors();
		QPainter p(this);
		p.setRenderHint(QPainter::Antialiasing);
		QRectF box = QRectF(rect()).adjusted(2, 2, -2, -2);
		qreal radius = Theme::px(9);
		if (isChecked() || hasFocus()) {
			// A light ring around it.
			p.setPen(Qt::NoPen);
			p.setBrush(isChecked() ? c.text : c.textSoft);
			p.drawRoundedRect(QRectF(rect()), radius + 2, radius + 2);
		}
		p.setPen(Qt::NoPen);
		QColor shown = Theme::accentFor(m_color);
		p.setBrush(isChecked() ? c.window : shown);
		p.drawRoundedRect(box, radius, radius);
		if (isChecked()) {
			// A dark ring inside the light one, then the color.
			p.setBrush(shown);
			p.drawRoundedRect(box.adjusted(2, 2, -2, -2), radius - 2, radius - 2);
			int size = qMin(Theme::px(16), int(box.width() * 0.6));
			p.drawPixmap(QPointF(box.center().x() - size / 2.0, box.center().y() - size / 2.0),
				     Theme::pixmap("check", c.onAccent, qRound(size / Theme::scale())));
		}
	}
	void keyPressEvent(QKeyEvent *event) override
	{
		// Arrows move along the row (and pick the color).
		QWidget *row = parentWidget();
		// Swatch has no Q_OBJECT, which newer Qt 6 needs for findChildren.
		QList<Swatch *> all;
		if (row) {
			for (QObject *o : row->children()) {
				if (Swatch *s = dynamic_cast<Swatch *>(o)) {
					all.append(s);
				}
			}
		}
		int i = all.indexOf(this);
		int step = 0;
		if (event->key() == Qt::Key_Left || event->key() == Qt::Key_Up) {
			step = -1;
		} else if (event->key() == Qt::Key_Right || event->key() == Qt::Key_Down) {
			step = 1;
		}
		if (step && i >= 0 && i + step >= 0 && i + step < all.size()) {
			all.at(i + step)->setFocus();
			all.at(i + step)->click();
			return;
		}
		QAbstractButton::keyPressEvent(event);
	}
private:
	QColor m_color;
};

// The twelve swatches in a row that fills the width, each at most 40 px.
class SwatchRow : public QWidget
{
public:
	explicit SwatchRow(QWidget *parent = nullptr) : QWidget(parent)
	{
		QSizePolicy sp(QSizePolicy::Expanding, QSizePolicy::Preferred);
		sp.setHeightForWidth(true);
		setSizePolicy(sp);
	}
	void add(Swatch *s)
	{
		s->setParent(this);
		m_swatches.append(s);
	}
	bool hasHeightForWidth() const override
	{
		return true;
	}
	int heightForWidth(int w) const override
	{
		return cell(w);
	}
	QSize sizeHint() const override
	{
		int n = m_swatches.size();
		int w = n * (Theme::px(40) + 4) + qMax(0, n - 1) * Theme::px(6);
		return QSize(w, cell(w));
	}
	QSize minimumSizeHint() const override
	{
		int n = m_swatches.size();
		int w = n * (Theme::px(18) + 4) + qMax(0, n - 1) * Theme::px(3);
		return QSize(w, cell(w));
	}
protected:
	int cell(int w) const
	{
		int n = qMax(1, m_swatches.size());
		int fit = (w - (n - 1) * Theme::px(6)) / n;
		return qBound(Theme::px(18) + 4, fit, Theme::px(40) + 4);
	}
	void resizeEvent(QResizeEvent *event) override
	{
		QWidget::resizeEvent(event);
		int n = m_swatches.size();
		if (!n) {
			return;
		}
		int s = cell(width());
		// Spread out, like "justify-content: space-between".
		qreal gap = n > 1 ? qMax(0.0, (width() - n * s) / qreal(n - 1)) : 0;
		for (int i = 0; i < n; i++) {
			m_swatches.at(i)->setGeometry(qRound(i * (s + gap)), 0, s, s);
		}
	}
private:
	QList<Swatch *> m_swatches;
};

// A number box that only takes the mouse wheel once it has the focus, so
// scrolling the page doesn't change it.
class NumberBox : public QSpinBox
{
public:
	explicit NumberBox(QWidget *parent = nullptr) : QSpinBox(parent)
	{
		setButtonSymbols(QAbstractSpinBox::NoButtons);
		setAlignment(Qt::AlignCenter);
		setFocusPolicy(Qt::StrongFocus);
		setFixedSize(Theme::px(64), Theme::px(32));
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

// The gray box under a switch with its details (folder, days).
class SubBox : public QWidget
{
public:
	explicit SubBox(QWidget *parent = nullptr) : QWidget(parent)
	{
	}
protected:
	void paintEvent(QPaintEvent *event) override
	{
		Q_UNUSED(event);
		QPainter p(this);
		p.setRenderHint(QPainter::Antialiasing);
		p.setPen(Qt::NoPen);
		p.setBrush(Theme::colors().inset);
		p.drawRoundedRect(QRectF(rect()), Theme::px(12), Theme::px(12));
	}
};

QString lockText(int minutes)
{
	if (minutes <= 0) {
		return "Never";
	} else if (minutes % 60 == 0) {
		int hours = minutes / 60;
		return hours == 1 ? QString("1 hour") : QString("%1 hours").arg(hours);
	}
	return minutes == 1 ? QString("1 minute") : QString("%1 minutes").arg(minutes);
}

// A panel's heading, with the padding of Settings.
QWidget *panelTitle(const QString &text)
{
	QWidget *w = new QWidget();
	QVBoxLayout *l = new QVBoxLayout(w);
	l->setContentsMargins(Theme::px(22), Theme::px(18), Theme::px(22), Theme::px(14));
	l->addWidget(sectionTitle(text, Theme::colors().text));
	return w;
}

// The title and the line under it, on the left of a row.
QWidget *rowWords(const QString &title, const QString &text, QLabel **titleOut = nullptr, QLabel **textOut = nullptr)
{
	const Theme::Palette &c = Theme::colors();
	QWidget *w = new QWidget();
	QVBoxLayout *l = new QVBoxLayout(w);
	l->setContentsMargins(0, 0, 0, 0);
	l->setSpacing(Theme::px(3));
	QLabel *t = makeLabel(title, 14, 600, c.text);
	l->addWidget(t);
	QLabel *x = makeLabel(text, 13, 400, c.textSoft);
	l->addWidget(x);
	if (titleOut) {
		*titleOut = t;
	}
	if (textOut) {
		*textOut = x;
	}
	return w;
}

// A row of a Settings panel: a line above it, the words on the left and
// the control on the right (under the words when it's narrow).
SettingRow *addRow(QVBoxLayout *into, QWidget *words, QWidget *control, bool last, int minLeft = 180)
{
	SettingRow *row = new SettingRow(true, true);
	QVBoxLayout *l = new QVBoxLayout(row);
	l->setContentsMargins(Theme::px(22), Theme::px(15), Theme::px(22), Theme::px(last ? 18 : 15));
	l->setSpacing(Theme::px(12));
	if (control) {
		l->addWidget(new WrapRow(words, control, minLeft));
	} else {
		l->addWidget(words);
	}
	into->addWidget(row);
	return row;
}

// "Copied passwords clear themselves", with a green check.
SettingRow *addFact(QVBoxLayout *into, const QString &title, const QString &text, bool last)
{
	SettingRow *row = new SettingRow(true, true);
	QHBoxLayout *l = new QHBoxLayout(row);
	l->setContentsMargins(Theme::px(22), Theme::px(15), Theme::px(22), Theme::px(last ? 18 : 15));
	l->setSpacing(Theme::px(12));
	QLabel *icon = iconLabel("check", Theme::colors().success, 18);
	l->addWidget(icon, 0, Qt::AlignTop);
	l->addWidget(rowWords(title, text), 1);
	into->addWidget(row);
	return row;
}

QHBoxLayout *everyDays(QSpinBox *box)
{
	const Theme::Palette &c = Theme::colors();
	QHBoxLayout *l = new QHBoxLayout();
	l->setSpacing(Theme::px(10));
	l->addWidget(makeLabel("Every", 13, 400, c.buttonText, false));
	l->addWidget(box);
	l->addWidget(makeLabel("days", 13, 400, c.buttonText, false));
	l->addStretch(1);
	return l;
}

}

QStringList SettingsPage::accentNames()
{
	return QStringList() << "Brass" << "Tangerine" << "Rose" << "Orchid" << "Violet" << "Blue"
			     << "Sky" << "Teal" << "Green" << "Lime" << "Sand" << "Silver";
}

SettingsPage::SettingsPage(MainWindow *mainWindow, QWidget *parent) :
	QWidget(parent),
	m_mainWindow(mainWindow),
	m_standalone(false),
	m_tray(nullptr),
	m_portable(nullptr),
	m_portableText(nullptr)
{
	const Theme::Palette &c = Theme::colors();
	QVBoxLayout *top = new QVBoxLayout(this);
	top->setContentsMargins(0, 0, 0, 0);
	top->setSpacing(0);
	m_scroll = new QScrollArea();
	m_scroll->setFrameShape(QFrame::NoFrame);
	m_scroll->setWidgetResizable(true);
	m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	m_scroll->setStyleSheet("QScrollArea { background: transparent; border: none; }");
	top->addWidget(m_scroll);

	QWidget *content = new QWidget();
	QVBoxLayout *l = new QVBoxLayout(content);
	l->setContentsMargins(Theme::px(36), Theme::px(28), Theme::px(36), Theme::px(40));
	l->setSpacing(Theme::px(22));

	//
	// "Settings"
	//
	QVBoxLayout *head = new QVBoxLayout();
	head->setSpacing(Theme::px(3));
	head->addWidget(makeLabel("Settings", 24, 700, c.text));
	m_headerText = new QLabel();
	Theme::styleLabel(m_headerText, 13, 400, c.textSoft);
	m_headerText->setTextFormat(Qt::RichText);
	m_headerText->setWordWrap(true);
	m_headerText->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);
	connect(m_headerText, &QLabel::linkActivated, this, [this]() { emit deviceRequested(); });
	head->addWidget(m_headerText);
	l->addLayout(head);

	ResponsiveRow *columns = new ResponsiveRow(380, 18, 18);
	QWidget *left = new QWidget();
	QVBoxLayout *ll = new QVBoxLayout(left);
	ll->setContentsMargins(0, 0, 0, 0);
	ll->setSpacing(Theme::px(18));
	QWidget *right = new QWidget();
	QVBoxLayout *rl = new QVBoxLayout(right);
	rl->setContentsMargins(0, 0, 0, 0);
	rl->setSpacing(Theme::px(18));

	//
	// Look and feel
	//
	Panel *look = new Panel();
	QVBoxLayout *lk = new QVBoxLayout(look);
	lk->setContentsMargins(0, 0, 0, 0);
	lk->setSpacing(0);
	lk->addWidget(panelTitle("Look and feel"));

	m_theme = new Segmented(QStringList() << "Match system" << "Light" << "Dark", "Theme");
	connect(m_theme, SIGNAL(currentChanged(int)), this, SLOT(pickTheme(int)));
	addRow(lk, rowWords("Theme", "Or follow your computer."), m_theme, false, 140);

	QWidget *accentWords = new QWidget();
	QVBoxLayout *aw = new QVBoxLayout(accentWords);
	aw->setContentsMargins(0, 0, 0, 0);
	aw->setSpacing(Theme::px(12));
	QHBoxLayout *accentHead = new QHBoxLayout();
	accentHead->setSpacing(Theme::px(10));
	accentHead->addWidget(makeLabel("Accent color", 14, 600, c.text, false), 0, Qt::AlignTop);
	m_accentText = makeLabel(QString(), 13, 400, c.textSoft);
	accentHead->addWidget(m_accentText, 1, Qt::AlignTop);
	aw->addLayout(accentHead);
	SwatchRow *swatches = new SwatchRow();
	swatches->setAccessibleName("Accent color");
	QStringList names = accentNames();
	const QVector<QColor> &choices = Theme::accentChoices();
	for (int i = 0; i < choices.size(); i++) {
		Swatch *s = new Swatch(choices.at(i), names.value(i));
		swatches->add(s);
		m_swatches.append(s);
		connect(s, &QAbstractButton::clicked, this, [this, i]() { pickAccent(i); });
	}
	aw->addWidget(swatches);
	addRow(lk, accentWords, nullptr, false);

	m_spacing = new Segmented(QStringList() << "Comfortable" << "Compact", "List spacing");
	connect(m_spacing, SIGNAL(currentChanged(int)), this, SLOT(spacingChanged(int)));
	addRow(lk, rowWords("List spacing", "Compact fits more entries on screen."), m_spacing, false);

	QWidget *iconButtons = new QWidget();
	QHBoxLayout *ib = new QHBoxLayout(iconButtons);
	ib->setContentsMargins(0, 0, 0, 0);
	ib->setSpacing(Theme::px(8));
	ThemeButton *importIcons = rowButton("Import icon pack\u2026");
	importIcons->setMetrics(36, 10, 13, 13);
	connect(importIcons, SIGNAL(clicked()), this, SLOT(importIconPack()));
	ib->addWidget(importIcons);
	m_builtInIcons = rowButton("Use built-in icons");
	m_builtInIcons->setMetrics(36, 10, 13, 13);
	connect(m_builtInIcons, SIGNAL(clicked()), this, SLOT(removeIconPack()));
	ib->addWidget(m_builtInIcons);
	addRow(lk, rowWords("Entry icons", QString(), nullptr, &m_iconPackText), iconButtons, true, 220);
	ll->addWidget(look);

	//
	// Locking and privacy
	//
	Panel *lock = new Panel();
	QVBoxLayout *lc = new QVBoxLayout(lock);
	lc->setContentsMargins(0, 0, 0, 0);
	lc->setSpacing(0);
	lc->addWidget(panelTitle("Locking and privacy"));
	m_lockChoice = new ThemeButton(QString(), ThemeButton::Outline);
	m_lockChoice->setMetrics(38, 10, 14, 12);
	m_lockChoice->setTrailingIcon("chevron");
	connect(m_lockChoice, SIGNAL(clicked()), this, SLOT(showLockMenu()));
	addRow(lc, rowWords("Lock after", "When you haven\u2019t used Signet for this long."), m_lockChoice, false, 200);
	addFact(lc, "Copied passwords clear themselves",
		QString("After %1 seconds, and they\u2019re marked so clipboard history and sync leave them out.")
		.arg(SafeActions::clipboardClearSeconds), false);
	addFact(lc, "Opened passwords are forgotten",
		"This app wipes them from memory 60 seconds after reading them from the Signet.", true);
	ll->addWidget(lock);
	ll->addStretch(1);

	//
	// Automatic backups
	//
	Panel *backups = new Panel();
	m_backupsPanel = backups;
	QVBoxLayout *bk = new QVBoxLayout(backups);
	bk->setContentsMargins(0, 0, 0, 0);
	bk->setSpacing(0);
	bk->addWidget(panelTitle("Automatic backups"));

	QWidget *localPart = new QWidget();
	QVBoxLayout *lp = new QVBoxLayout(localPart);
	lp->setContentsMargins(0, 0, 0, 0);
	lp->setSpacing(Theme::px(12));
	m_localSwitch = new ToggleSwitch("Back up to this computer");
	connect(m_localSwitch, SIGNAL(toggled(bool)), this, SLOT(localToggled(bool)));
	QHBoxLayout *lh = new QHBoxLayout();
	lh->setSpacing(Theme::px(16));
	lh->addWidget(rowWords("Back up to this computer", "Right after you unlock, when one is due."), 1);
	lh->addWidget(m_localSwitch, 0, Qt::AlignVCenter);
	lp->addLayout(lh);
	m_localBox = new SubBox();
	QVBoxLayout *lb = new QVBoxLayout(m_localBox);
	lb->setContentsMargins(Theme::px(14), Theme::px(12), Theme::px(14), Theme::px(12));
	lb->setSpacing(Theme::px(10));
	QHBoxLayout *folderRow = new QHBoxLayout();
	folderRow->setSpacing(Theme::px(10));
	m_localFolder = makeLabel(QString(), 13, 400, c.buttonText);
	folderRow->addWidget(m_localFolder, 1);
	ThemeButton *changeFolder = new ThemeButton("Change folder\u2026", ThemeButton::Outline);
	changeFolder->setMetrics(32, 9, 12, 11);
	connect(changeFolder, SIGNAL(clicked()), this, SLOT(changeLocalFolder()));
	folderRow->addWidget(changeFolder, 0, Qt::AlignVCenter);
	lb->addLayout(folderRow);
	m_localDays = new NumberBox();
	m_localDays->setRange(1, 60);
	m_localDays->setAccessibleName("Back up to this computer every this many days");
	connect(m_localDays, SIGNAL(valueChanged(int)), this, SLOT(localDaysChanged(int)));
	m_fields.append(m_localDays);
	lb->addLayout(everyDays(m_localDays));
	lp->addWidget(m_localBox);
	addRow(bk, localPart, nullptr, false);

	QWidget *usbPart = new QWidget();
	QVBoxLayout *up = new QVBoxLayout(usbPart);
	up->setContentsMargins(0, 0, 0, 0);
	up->setSpacing(Theme::px(12));
	m_removableSwitch = new ToggleSwitch("Back up to a USB drive");
	connect(m_removableSwitch, SIGNAL(toggled(bool)), this, SLOT(removableToggled(bool)));
	QHBoxLayout *uh = new QHBoxLayout();
	uh->setSpacing(Theme::px(16));
	uh->addWidget(rowWords("Back up to a USB drive", "Right after you unlock, when one is due, you\u2019re asked "
			       "to plug in the drive named below."), 1);
	uh->addWidget(m_removableSwitch, 0, Qt::AlignVCenter);
	up->addLayout(uh);
	m_removableBox = new SubBox();
	QGridLayout *ub = new QGridLayout(m_removableBox);
	ub->setContentsMargins(Theme::px(14), Theme::px(12), Theme::px(14), Theme::px(12));
	ub->setHorizontalSpacing(Theme::px(10));
	ub->setVerticalSpacing(Theme::px(10));
	auto field = [&](const QString &label, QLineEdit **out, int column) {
		QVBoxLayout *fl = new QVBoxLayout();
		fl->setSpacing(Theme::px(5));
		QLabel *name = makeLabel(label, 12, 400, c.textSoft, false);
		fl->addWidget(name);
		QLineEdit *edit = new QLineEdit();
		edit->setFixedHeight(Theme::px(34));
		edit->setAccessibleName(label);
		connect(edit, SIGNAL(editingFinished()), this, SLOT(removableFieldsEdited()));
		fl->addWidget(edit);
		m_fields.append(edit);
		ub->addLayout(fl, 0, column);
		*out = edit;
	};
	field("Drive name", &m_driveName, 0);
	field("Folder on the drive", &m_driveFolder, 1);
	m_removableDays = new NumberBox();
	m_removableDays->setRange(1, 60);
	m_removableDays->setAccessibleName("Back up to the USB drive every this many days");
	connect(m_removableDays, SIGNAL(valueChanged(int)), this, SLOT(removableDaysChanged(int)));
	m_fields.append(m_removableDays);
	ub->addLayout(everyDays(m_removableDays), 1, 0, 1, 2);
	up->addWidget(m_removableBox);
	addRow(bk, usbPart, nullptr, true);
	rl->addWidget(backups);

	//
	// Typing
	//
	Panel *typing = new Panel();
	QVBoxLayout *ty = new QVBoxLayout(typing);
	ty->setContentsMargins(0, 0, 0, 0);
	ty->setSpacing(0);
	ty->addWidget(panelTitle("Typing"));
	m_keyboardButton = rowButton("Set up\u2026");
	m_keyboardButton->setMetrics(36, 10, 13, 13);
	connect(m_keyboardButton, SIGNAL(clicked()), this, SLOT(setUpKeyboard()));
	addRow(ty, rowWords(QString(), QString(), &m_keyboardTitle, &m_keyboardText), m_keyboardButton, true, 220);
	rl->addWidget(typing);

	//
	// This app
	//
	bool tray = true;
#ifdef Q_OS_MACOS
	tray = false;
#endif
	bool portable = AppDirs::portableSupported();
	if (tray || portable) {
		Panel *app = new Panel();
		QVBoxLayout *ap = new QVBoxLayout(app);
		ap->setContentsMargins(0, 0, 0, 0);
		ap->setSpacing(0);
		ap->addWidget(panelTitle("This app"));
		if (tray) {
			m_tray = new ToggleSwitch("Minimize to the system tray");
			connect(m_tray, SIGNAL(toggled(bool)), this, SLOT(trayToggled(bool)));
			addRow(ap, rowWords("Minimize to the system tray", "Minimizing the window puts Signet in the "
					    "system tray instead of the taskbar."), m_tray, !portable, 160);
		}
		if (portable) {
			m_portable = new ToggleSwitch("Portable mode");
			connect(m_portable, SIGNAL(toggled(bool)), this, SLOT(portableToggled(bool)));
			addRow(ap, rowWords("Portable mode", QString(), nullptr, &m_portableText), m_portable, true, 160);
		}
		rl->addWidget(app);
	}
	rl->addStretch(1);

	columns->addWidget(left);
	columns->addWidget(right);
	l->addWidget(columns);
	l->addStretch(1);

	m_scroll->setWidget(content);
	// setWidget() turns this on; the page paints its own background.
	content->setAutoFillBackground(false);
	m_scroll->viewport()->setAutoFillBackground(false);

	connect(Theme::Notifier::get(), SIGNAL(changed()), this, SLOT(lookChanged()));
	restyleFields();
	refresh();
}

void SettingsPage::paintEvent(QPaintEvent *event)
{
	Q_UNUSED(event);
	QPainter p(this);
	p.fillRect(rect(), Theme::colors().window);
}

void SettingsPage::showEvent(QShowEvent *event)
{
	QWidget::showEvent(event);
	refresh();
}

void SettingsPage::save()
{
	m_mainWindow->saveSettings();
}

void SettingsPage::setStandalone(bool standalone)
{
	m_standalone = standalone;
	updateHeaderText();
}

void SettingsPage::updateHeaderText()
{
	if (m_standalone) {
		m_headerText->setText("Changes apply right away. These settings stay on this computer, not on the "
				      "Signet.");
		return;
	}
	m_headerText->setText(QString("Changes apply right away. These settings stay on this computer, not on the "
				      "Signet. YubiKey and unlock options are under <a href=\"device\" style=\"color: %1; "
				      "font-weight: 600; text-decoration: none\">Device and backups</a>.")
			      .arg(Theme::accent().name()));
}

void SettingsPage::restyleFields()
{
	for (QWidget *w : m_fields) {
		styleField(w);
	}
}

void SettingsPage::refresh()
{
	const Theme::Palette &c = Theme::colors();
	localSettings *s = m_mainWindow->getSettings();
	updateHeaderText();

	// Look and feel
	{
		QSignalBlocker block(m_theme);
		Theme::Mode mode = Theme::mode();
		m_theme->setCurrent(mode == Theme::System ? 0 : (mode == Theme::Light ? 1 : 2));
	}
	QColor accent = Theme::chosenAccent();
	QStringList names = accentNames();
	QString accentName = "A color of your own";
	for (int i = 0; i < m_swatches.size(); i++) {
		Swatch *sw = static_cast<Swatch *>(m_swatches.at(i));
		bool on = sw->color().rgb() == accent.rgb();
		sw->setChecked(on);
		if (on) {
			accentName = names.value(i);
		}
	}
	m_accentText->setText(accentName + ". Buttons, highlights and the sidebar change right away.");
	{
		QSignalBlocker block(m_spacing);
		m_spacing->setCurrent(s->compactList ? 1 : 0);
	}
	updateIconPackText();

	// Locking
	m_lockChoice->setText(lockText(s->autoLockMinutes));
	m_lockChoice->setAccessibleName("Lock after: " + lockText(s->autoLockMinutes));

	// Automatic backups
	{
		QSignalBlocker b1(m_localSwitch), b2(m_localDays), b3(m_removableSwitch), b4(m_removableDays);
		m_localSwitch->setChecked(s->localBackups);
		m_localDays->setValue(qBound(1, s->localBackupInterval, 60));
		m_removableSwitch->setChecked(s->removableBackups);
		m_removableDays->setValue(qBound(1, s->removableBackupInterval, 60));
	}
	m_localBox->setVisible(s->localBackups);
	m_localFolder->setText(DevicePage::folderText(s->localBackupPath));
	m_localFolder->setToolTip(QDir::toNativeSeparators(s->localBackupPath));
	m_removableBox->setVisible(s->removableBackups);
	if (!m_driveName->hasFocus()) {
		m_driveName->setText(s->removableBackupVolume);
	}
	if (!m_driveFolder->hasFocus()) {
		m_driveFolder->setText(s->removableBackupPath);
	}

	// Typing
	bool configured = !s->keyboardLayouts.isEmpty();
	if (configured) {
		m_keyboardTitle->setText("Keyboard layout: set up for this computer");
		m_keyboardText->setText("The Signet types like a keyboard, so this must match the layout this computer "
					"uses.");
		Theme::styleLabel(m_keyboardText, 13, 400, c.textSoft);
		m_keyboardButton->setText("Set up again\u2026");
	} else {
		m_keyboardTitle->setText("Keyboard layout: English (US)");
		QLocale input = QApplication::inputMethod()->locale();
		bool usEnglish = (input.language() == QLocale::English && input.country() == QLocale::UnitedStates) ||
				 input == QLocale::c();
		if (usEnglish) {
			m_keyboardText->setText("The Signet types like a keyboard, so this must match the layout this "
						"computer uses.");
			Theme::styleLabel(m_keyboardText, 13, 400, c.textSoft);
		} else {
			m_keyboardText->setText("This computer seems to use another layout. Set it up, or the Signet "
						"types some characters wrong.");
			Theme::styleLabel(m_keyboardText, 13, 400, c.warning);
		}
		m_keyboardButton->setText("Set up\u2026");
	}

	// This app
	if (m_tray) {
		QSignalBlocker block(m_tray);
		m_tray->setChecked(s->minimizeToTray);
	}
	if (m_portable) {
		QSignalBlocker block(m_portable);
		m_portable->setChecked(AppDirs::isPortable());
		m_portableText->setText("Keep the settings in the same folder as the Signet program, for example on a "
					"USB stick. Now in " + QDir::toNativeSeparators(AppDirs::configDir()) + ".");
	}
}

void SettingsPage::showBackups()
{
	QTimer::singleShot(0, this, [this]() {
		m_scroll->ensureWidgetVisible(m_backupsPanel, 0, Theme::px(24));
		m_localSwitch->setFocus(Qt::OtherFocusReason);
	});
}

void SettingsPage::pickAccent(int index)
{
	const QVector<QColor> &choices = Theme::accentChoices();
	if (index < 0 || index >= choices.size()) {
		return;
	}
	QColor color = choices.at(index);
	m_mainWindow->getSettings()->accentColor = color.name();
	save();
	// The whole window changes, this page too (see lookChanged()).
	Theme::setAccent(color);
}

void SettingsPage::pickTheme(int index)
{
	Theme::Mode mode = index == 0 ? Theme::System : (index == 1 ? Theme::Light : Theme::Dark);
	m_mainWindow->getSettings()->theme = Theme::modeName(mode);
	save();
	Theme::setMode(mode);
	// Light and dark can look the same (System on a dark computer), so
	// the row is set again either way.
	refresh();
}

void SettingsPage::lookChanged()
{
	restyleFields();
	refresh();
}

void SettingsPage::spacingChanged(int index)
{
	bool compact = (index == 1);
	m_mainWindow->getSettings()->compactList = compact;
	save();
	emit listSpacingChanged(compact);
}

void SettingsPage::updateIconPackText()
{
	EntryIconProvider::PackInfo pack = EntryIconProvider::activePack();
	QString name = pack.name.isEmpty() ? QString("An icon pack") : pack.name;
	QString text = name;
	if (pack.version) {
		text += QString(", version %1").arg(pack.version);
	}
	text += QString(": %1 icons, %2. Entries without one get a letter.")
		.arg(QLocale().toString(pack.iconCount))
		.arg(pack.imported ? "imported" : "built in");
	m_iconPackText->setText(text);
	m_builtInIcons->setVisible(pack.imported);
}

void SettingsPage::importIconPack()
{
	QString file = QFileDialog::getOpenFileName(this, "Import icon pack",
				QStandardPaths::writableLocation(QStandardPaths::DownloadLocation),
				"Icon pack (*.zip)");
	if (file.isEmpty()) {
		return;
	}
	QString error;
	if (!EntryIconProvider::importPack(file, &error)) {
		SignetApplication::messageBoxError(QMessageBox::Warning, "Import icon pack",
			"This icon pack could not be imported. " + error, this);
		return;
	}
	updateIconPackText();
}

void SettingsPage::removeIconPack()
{
	QString error;
	if (!EntryIconProvider::removeImportedPack(&error)) {
		SignetApplication::messageBoxError(QMessageBox::Warning, "Use built-in icons", error, this);
		return;
	}
	updateIconPackText();
}

void SettingsPage::showLockMenu()
{
	localSettings *s = m_mainWindow->getSettings();
	int current = s->autoLockMinutes;
	QList<int> choices;
	choices << 0 << 1 << 5 << 10 << 15 << 30 << 60;
	if (current > 0 && !choices.contains(current)) {
		choices.append(current);
		std::sort(choices.begin(), choices.end());
	}
	QMenu menu(this);
	QActionGroup group(&menu);
	for (int minutes : choices) {
		QAction *a = menu.addAction(lockText(minutes));
		a->setCheckable(true);
		a->setChecked(minutes == current || (minutes == 0 && current <= 0));
		a->setData(QVariant(minutes));
		group.addAction(a);
	}
	QAction *chosen = menu.exec(m_lockChoice->mapToGlobal(QPoint(0, m_lockChoice->height() + Theme::px(4))));
	if (!chosen) {
		return;
	}
	int minutes = chosen->data().toInt();
	if (minutes != current) {
		s->autoLockMinutes = qBound(0, minutes, 240);
		save();
		m_mainWindow->restartAutoLockTimer();
		refresh();
	}
}

void SettingsPage::localToggled(bool on)
{
	m_mainWindow->getSettings()->localBackups = on;
	save();
	refresh();
}

void SettingsPage::removableToggled(bool on)
{
	m_mainWindow->getSettings()->removableBackups = on;
	save();
	refresh();
	if (on && m_driveName->text().trimmed().isEmpty()) {
		m_driveName->setFocus();
	}
}

void SettingsPage::changeLocalFolder()
{
	localSettings *s = m_mainWindow->getSettings();
	QString dir = QFileDialog::getExistingDirectory(this, "Folder for backups on this computer", s->localBackupPath);
	if (dir.isEmpty()) {
		return;
	}
	s->localBackupPath = QDir::cleanPath(dir);
	save();
	refresh();
}

void SettingsPage::localDaysChanged(int days)
{
	m_mainWindow->getSettings()->localBackupInterval = days;
	save();
}

void SettingsPage::removableDaysChanged(int days)
{
	m_mainWindow->getSettings()->removableBackupInterval = days;
	save();
}

void SettingsPage::removableFieldsEdited()
{
	localSettings *s = m_mainWindow->getSettings();
	QString volume = m_driveName->text().trimmed();
	QString folder = m_driveFolder->text().trimmed();
	if (volume == s->removableBackupVolume && folder == s->removableBackupPath) {
		return;
	}
	s->removableBackupVolume = volume;
	s->removableBackupPath = folder;
	save();
}

void SettingsPage::setUpKeyboard()
{
	if (m_keyboardTester) {
		m_keyboardTester->raise();
		return;
	}
	QVector<struct signetdev_key> currentLayout;
	int n_keys;
	const signetdev_key *keymap = ::signetdev_get_keymap(&n_keys);
	for (int i = 0; i < n_keys; i++) {
		currentLayout.append(keymap[i]);
	}
	m_keyboardTester = new KeyboardLayoutTester(currentLayout, this);
	connect(m_keyboardTester, SIGNAL(closing(bool)), this, SLOT(keyboardTesterClosing(bool)));
	connect(m_keyboardTester, SIGNAL(applyChanges()), this, SLOT(applyKeyboardLayout()));
	m_keyboardTester->setWindowModality(Qt::WindowModal);
	m_keyboardTester->show();
}

void SettingsPage::applyKeyboardLayout()
{
	if (!m_keyboardTester) {
		return;
	}
	localSettings *s = m_mainWindow->getSettings();
	auto layout = m_keyboardTester->getLayout();
	::signetdev_set_keymap(layout.data(), layout.size());
	s->activeKeyboardLayout = QString("current");
	s->keyboardLayouts.insert("current", layout);
	save();
	refresh();
}

void SettingsPage::keyboardTesterClosing(bool applyChanges)
{
	if (applyChanges) {
		applyKeyboardLayout();
	}
	if (m_keyboardTester) {
		m_keyboardTester->deleteLater();
	}
}

void SettingsPage::trayToggled(bool on)
{
	m_mainWindow->getSettings()->minimizeToTray = on;
	save();
}

void SettingsPage::portableToggled(bool on)
{
	if (on == AppDirs::isPortable()) {
		return;
	}
	localSettings *s = m_mainWindow->getSettings();
	// Write the current settings first so there is a config.json to move.
	save();
	QString error;
	if (!AppDirs::setPortable(on, &error)) {
		refresh();
		SignetApplication::messageBoxError(QMessageBox::Warning, "Portable mode", error, this);
		return;
	}
	// The icon pack moved with the settings, so redraw icons from there.
	emit IconPackNotifier::get()->changed();

	// If backups still go to the default folder, offer the matching
	// default for the new mode. Existing backups are never moved.
	QString docsDefault = QDir::cleanPath(
		QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + "/SignetBackups");
	QString portableDefault = QDir::cleanPath(AppDirs::programDir() + "/SignetBackups");
	QString oldDefault = on ? docsDefault : portableDefault;
	QString newDefault = on ? portableDefault : docsDefault;
	if (QDir::cleanPath(s->localBackupPath) == oldDefault) {
		QMessageBox box(QMessageBox::Question, "Portable mode", "Move new backups too?",
				QMessageBox::Yes | QMessageBox::No, this);
		box.setInformativeText("Backups go in " + QDir::toNativeSeparators(oldDefault) + ". Save new ones in " +
				       QDir::toNativeSeparators(newDefault) + " instead? Backups you already have stay "
				       "where they are.");
		box.button(QMessageBox::Yes)->setText("Move new backups");
		box.button(QMessageBox::No)->setText("Keep the old folder");
		box.setDefaultButton(QMessageBox::Yes);
		if (box.exec() == QMessageBox::Yes) {
			s->localBackupPath = newDefault;
		}
	}
	save();
	refresh();
}

SettingsWindow::SettingsWindow(MainWindow *mainWindow, bool firstRun) :
	QDialog(mainWindow)
{
	setWindowTitle(firstRun ? "Set up Signet on this computer" : "Settings");
	setAttribute(Qt::WA_StyledBackground, false);
	QVBoxLayout *outer = new QVBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);
	outer->setSpacing(0);
	m_page = new SettingsPage(mainWindow);
	m_page->setStandalone(true);
	outer->addWidget(m_page, 1);

	QWidget *foot = new SettingRow(true, true);
	QHBoxLayout *buttons = new QHBoxLayout(foot);
	buttons->setContentsMargins(Theme::px(24), Theme::px(16), Theme::px(24), Theme::px(16));
	buttons->setSpacing(Theme::px(12));
	if (firstRun) {
		QLabel *note = makeLabel("You can change these later under Settings.", 13, 400,
					 Theme::colors().textSoft);
		buttons->addWidget(note, 1);
	} else {
		buttons->addStretch(1);
	}
	ThemeButton *done = new ThemeButton("Done", ThemeButton::Primary);
	done->setMetrics(40, 10, 14, 20);
	connect(done, SIGNAL(clicked()), this, SLOT(accept()));
	buttons->addWidget(done);
	outer->addWidget(foot);
	connect(Theme::Notifier::get(), SIGNAL(changed()), this, SLOT(update()));

	QRect screen = mainWindow ? mainWindow->screen()->availableGeometry() : QRect(0, 0, 1280, 900);
	resize(qMin(Theme::px(1000), screen.width() - Theme::px(40)),
	       qMin(Theme::px(820), screen.height() - Theme::px(60)));
	setMinimumSize(Theme::px(480), Theme::px(420));
}

void SettingsWindow::paintEvent(QPaintEvent *event)
{
	Q_UNUSED(event);
	QPainter p(this);
	p.fillRect(rect(), Theme::colors().window);
}

#include "paneldialog.h"
#include "hwkey/loginkey.h"
#include "hwkey/passwordstrength.h"

#include <QProgressBar>

#include "entryform.h"
#include "pagewidgets.h"
#include "theme.h"

#include <QAction>
#include <QBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>

using namespace PageUi;

PanelDialog::PanelDialog(const QString &title, const QString &icon, const QString &subtitle, QWidget *parent) :
	QDialog(parent)
{
	const Theme::Palette &c = Theme::colors();
	setWindowTitle(title);
	setAttribute(Qt::WA_StyledBackground, false);

	QVBoxLayout *outer = new QVBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);
	outer->setSpacing(0);

	m_tile = new EntryForm::IconTile(icon);
	m_title = makeLabel(title, 20, 700, c.text, false);
	m_title->setTextFormat(Qt::PlainText);
	QWidget *head = new QWidget();
	QHBoxLayout *hl = new QHBoxLayout(head);
	hl->setContentsMargins(Theme::px(24), Theme::px(24), Theme::px(24), Theme::px(4));
	hl->setSpacing(Theme::px(16));
	hl->addWidget(m_tile, 0, Qt::AlignVCenter);
	QVBoxLayout *words = new QVBoxLayout();
	words->setSpacing(Theme::px(3));
	words->addWidget(m_title);
	m_subtitle = makeLabel(subtitle, 13, 400, c.textSoft);
	m_subtitle->setVisible(!subtitle.isEmpty());
	words->addWidget(m_subtitle);
	hl->addLayout(words, 1);
	outer->addWidget(head);

	EntryForm::FormArea *scroll = new EntryForm::FormArea();
	QWidget *form = new QWidget();
	form->setAutoFillBackground(false);
	m_body = new QVBoxLayout(form);
	m_body->setContentsMargins(Theme::px(24), Theme::px(20), Theme::px(24), Theme::px(22));
	m_body->setSpacing(Theme::px(7));
	m_body->setAlignment(Qt::AlignTop);
	m_target = m_body;
	scroll->setWidget(form);
	outer->addWidget(scroll, 1);

	QWidget *foot = new SettingRow(true, true);
	QHBoxLayout *buttons = new QHBoxLayout(foot);
	buttons->setContentsMargins(Theme::px(24), Theme::px(16), Theme::px(24), Theme::px(16));
	buttons->setSpacing(Theme::px(12));
	m_footerIcon = iconLabel("device", c.textSoft, 18);
	m_footerIcon->hide();
	buttons->addWidget(m_footerIcon, 0, Qt::AlignVCenter);
	m_footerNote = makeLabel(QString(), 13, 400, c.textSoft);
	m_footerNote->hide();
	buttons->addWidget(m_footerNote, 1);
	buttons->addStretch(0);
	m_cancel = new ThemeButton("Cancel", ThemeButton::Outline);
	m_cancel->setMetrics(40, 10, 14, 16);
	buttons->addWidget(m_cancel);
	m_primary = new ThemeButton(QString(), ThemeButton::Primary);
	m_primary->setMetrics(40, 10, 14, 20);
	m_primary->hide();
	buttons->addWidget(m_primary);
	outer->addWidget(foot);

	connect(m_cancel, SIGNAL(clicked()), this, SLOT(reject()));
	connect(Theme::Notifier::get(), SIGNAL(changed()), this, SLOT(restyle()));
}

ThemeButton *PanelDialog::addFooterButton(const QString &text, ThemeButton::Kind kind)
{
	ThemeButton *b = new ThemeButton(text, kind);
	b->setMetrics(40, 10, 14, 16);
	QHBoxLayout *buttons = qobject_cast<QHBoxLayout *>(m_cancel->parentWidget()->layout());
	buttons->insertWidget(buttons->indexOf(m_cancel) + 1, b);
	return b;
}

void PanelDialog::setPrimary(const QString &text, ThemeButton::Kind kind)
{
	m_primary->setText(text);
	m_primary->setKind(kind);
	m_primary->setVisible(!text.isEmpty());
	m_primary->updateGeometry();
}

void PanelDialog::setFooterNote(const QString &text, const QString &icon)
{
	m_footerNote->setText(text);
	m_footerNote->setVisible(!text.isEmpty());
	m_footerIcon->setVisible(!text.isEmpty() && !icon.isEmpty());
	if (!icon.isEmpty()) {
		m_footerIcon->setPixmap(Theme::pixmap(icon, Theme::colors().textSoft, 18));
	}
}

void PanelDialog::setTitle(const QString &title)
{
	setWindowTitle(title);
	m_title->setText(title);
}

void PanelDialog::setSubtitle(const QString &subtitle)
{
	m_subtitle->setText(subtitle);
	m_subtitle->setVisible(!subtitle.isEmpty());
}

void PanelDialog::finish(int width, int height, int minHeight)
{
	m_body->addStretch(1);
	styleInputs();
	EntryForm::sizeDialog(this, width, height, minHeight);
}

QLabel *PanelDialog::addLabel(const QString &text)
{
	QLabel *l = makeLabel(text, 13, 600, Theme::colors().buttonText, false);
	m_target->addWidget(l);
	return l;
}

QLabel *PanelDialog::addText(const QString &text)
{
	QLabel *l = makeLabel(text, 13, 400, Theme::colors().textSoft);
	m_target->addWidget(l);
	return l;
}

QLabel *PanelDialog::addError()
{
	QLabel *l = makeLabel(QString(), 13, 600, Theme::colors().danger);
	l->hide();
	m_target->addWidget(l);
	return l;
}

void PanelDialog::setError(QLabel *error, const QString &text)
{
	error->setText(text);
	error->setVisible(!text.isEmpty());
}

QLineEdit *PanelDialog::addInput(const QString &label, bool secret)
{
	QLineEdit *e = EntryForm::makeInput(label);
	m_target->addWidget(EntryForm::fieldLabel(label, e));
	m_target->addWidget(e);
	if (secret) {
		e->setEchoMode(QLineEdit::Password);
		EntryForm::addShowToggle(e, label.toLower());
	}
	m_inputs.append(e);
	// Return goes on to the main button, or to the next box while the
	// main button can't be used yet.
	connect(e, &QLineEdit::returnPressed, this, [this]() {
		if (m_primary->isVisible() && m_primary->isEnabled()) {
			m_primary->click();
		} else {
			focusNextChild();
		}
	});
	return e;
}

QProgressBar *PanelDialog::addProgress(const QString &label, QLabel **labelOut)
{
	QLabel *l = addLabel(label);
	QProgressBar *bar = new QProgressBar();
	bar->setRange(0, 100);
	bar->setTextVisible(false);
	bar->setFixedHeight(Theme::px(8));
	bar->setAccessibleName(label);
	m_target->addWidget(bar);
	m_bars.append(bar);
	styleBars();
	if (labelOut) {
		*labelOut = l;
	}
	return bar;
}

void PanelDialog::styleBars()
{
	const Theme::Palette &c = Theme::colors();
	QString css = QString("QProgressBar { background: %1; border: none; border-radius: %2px; } "
			      "QProgressBar::chunk { background: %3; border-radius: %2px; }")
		      .arg(c.midlight.name()).arg(Theme::px(4)).arg(Theme::accent().name());
	for (QProgressBar *bar : m_bars) {
		bar->setStyleSheet(css);
	}
	for (QProgressBar *bar : m_meters) {
		int v = bar->value();
		QColor color = v <= 25 ? c.danger : (v <= 50 ? c.warning : c.success);
		bar->setStyleSheet(QString("QProgressBar { background: %1; border: none; border-radius: %2px; } "
					   "QProgressBar::chunk { background: %3; border-radius: %2px; }")
				   .arg(c.midlight.name()).arg(Theme::px(3)).arg(color.name()));
	}
}

QWidget *PanelDialog::addStrengthMeter(QLineEdit *edit)
{
	QWidget *meter = new QWidget();
	QVBoxLayout *l = new QVBoxLayout(meter);
	l->setContentsMargins(0, Theme::px(2), 0, 0);
	l->setSpacing(Theme::px(5));
	QProgressBar *bar = new QProgressBar();
	bar->setRange(0, 100);
	bar->setTextVisible(false);
	bar->setFixedHeight(Theme::px(6));
	bar->setAccessibleName("Password strength");
	l->addWidget(bar);
	QLabel *text = makeLabel(QString(), 12, 400, Theme::colors().textSoft);
	l->addWidget(text);
	m_target->addWidget(meter);
	m_meters.append(bar);
	meter->hide();
	auto update = [this, meter, bar, text, edit]() {
		QString password = edit->text();
		if (password.isEmpty()) {
			meter->hide();
			return;
		}
		HwKey::PasswordStrength r = HwKey::ratePassword(password);
		HwKey::wipe(password);
		bar->setValue(25 * ((int)r.rating + 1));
		QString line = "Strength: " + r.label + ".";
		if (!r.advice.isEmpty()) {
			line += " " + r.advice;
		}
		text->setText(line);
		bar->setAccessibleDescription(r.label);
		styleBars();
		meter->show();
	};
	connect(edit, &QLineEdit::textChanged, meter, update);
	return meter;
}

bool PanelDialog::checkPasswordStrength(const QString &password, QLabel *error)
{
	HwKey::PasswordStrength r = HwKey::ratePassword(password);
	if (r.acceptable()) {
		return true;
	}
	setError(error, "That master password would be too quick to guess, so it can\u2019t be used. Use 5 or 6 "
		 "random, unrelated words instead.");
	return false;
}

void PanelDialog::addSpacing(int px)
{
	m_target->addSpacing(Theme::px(px));
}

ToggleSwitch *PanelDialog::addToggle(const QString &text)
{
	QHBoxLayout *row = new QHBoxLayout();
	row->setContentsMargins(0, Theme::px(2), 0, Theme::px(2));
	row->setSpacing(Theme::px(10));
	ToggleSwitch *toggle = new ToggleSwitch(text);
	row->addWidget(toggle, 0, Qt::AlignTop);
	QLabel *label = makeLabel(text, 13, 400, Theme::colors().buttonText);
	label->setBuddy(toggle);
	row->addWidget(label, 1);
	m_target->addLayout(row);
	return toggle;
}

EntryForm::ChoiceBox *PanelDialog::addUnlockTime(QLabel **help, int currentLevel)
{
	EntryForm::ChoiceBox *box = new EntryForm::ChoiceBox("Unlock time");
	// Unlock time L scrambles the password with scrypt N = 2^(11 + L).
	// Levels 1 to 3 (below N = 2^15) are no longer offered: the app
	// refuses them, because they make the password far too quick to guess.
	const int lowest = HwKey::MIN_LOG2N - 11;
	const int recommended = HwKey::RECOMMENDED_LOG2N - 11;
	for (int level = lowest; level <= 8; level++) {
		QString text = QString::number(level);
		if (level == lowest) {
			text += ": quickest";
		} else if (level == recommended) {
			text += ": balanced (recommended)";
		} else if (level == 8) {
			text += ": slowest, strongest";
		}
		box->addChoice(text, QString::number(level));
	}
	// Never offer less than the Signet has now.
	box->setCurrentData(QString::number(qBound(recommended, currentLevel, 8)));
	QLabel *label = addLabel("Unlock time");
	label->setBuddy(box);
	m_target->addWidget(box);
	QLabel *text = addText(QString("How long it takes to open the vault. Longer is harder to break into: "
				       "%1 meets today\u2019s guidance, and a phone takes a little longer than a "
				       "computer.").arg(recommended));
	if (help) {
		*help = text;
	}
	return box;
}

QWidget *PanelDialog::beginSection(const QString &title)
{
	QWidget *section = new QWidget();
	QVBoxLayout *l = new QVBoxLayout(section);
	l->setContentsMargins(0, Theme::px(16), 0, 0);
	l->setSpacing(Theme::px(7));
	if (!title.isEmpty()) {
		l->addWidget(makeLabel(title, 15, 700, Theme::colors().text, false));
		l->addSpacing(Theme::px(2));
	}
	m_body->addWidget(section);
	m_target = l;
	return section;
}

void PanelDialog::beginParts(QVBoxLayout *layout)
{
	m_target = layout;
}

void PanelDialog::endSection()
{
	m_target = m_body;
}

void PanelDialog::styleInputs()
{
	for (QLineEdit *e : m_inputs) {
		EntryForm::styleInput(e);
	}
}

void PanelDialog::restyle()
{
	styleInputs();
	styleBars();
	update();
}

void PanelDialog::paintEvent(QPaintEvent *event)
{
	Q_UNUSED(event);
	QPainter p(this);
	p.fillRect(rect(), Theme::colors().panel);
}

namespace EntryForm {

void addShowToggle(QLineEdit *edit, const QString &what)
{
	QAction *show = edit->addAction(QIcon(), QLineEdit::TrailingPosition);
	auto update = [edit, show, what]() {
		bool shown = edit->echoMode() == QLineEdit::Normal;
		show->setIcon(QIcon(Theme::pixmap(shown ? "eyeOff" : "eye", Theme::colors().textSoft, 18)));
		QString text = (shown ? "Hide " : "Show ") + what;
		show->setText(text);
		show->setToolTip(text);
	};
	QObject::connect(show, &QAction::triggered, edit, [edit, update]() {
		edit->setEchoMode(edit->echoMode() == QLineEdit::Normal ? QLineEdit::Password : QLineEdit::Normal);
		update();
	});
	QObject::connect(Theme::Notifier::get(), &Theme::Notifier::changed, edit, update);
	update();
}

}

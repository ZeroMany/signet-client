#include "devicepage.h"

#include "buttonwaitwidget.h"
#include "localsettings.h"
#include "mainwindow.h"
#include "signetapplication.h"
#include "theme.h"
#include "themebutton.h"
#include "pagewidgets.h"
#include "sealbackups.h"
#include "unlockpage.h"
#include "hwkey/loginkey.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QBoxLayout>
#include <QDir>
#include <QLabel>
#include <QLocale>
#include <QMenu>
#include <QPainter>
#include <QResizeEvent>
#include <QScrollArea>
#include <QShortcut>
#include <QStandardPaths>
#include <QVariantAnimation>

namespace {

// Colors of the small Signet drawing, as in the design.
const QColor kSignetBody("#3A414B");

QString daysText(int days)
{
	return days == 1 ? QString("1 day") : QString("%1 days").arg(days);
}

QColor toneColor(ActivityCard::Tone tone)
{
	return tone == ActivityCard::Danger ? Theme::colors().danger : Theme::accent();
}

}

//
// The Signet in a rounded square: its button glows while the app waits
// for a press, and its light is green once the press was taken.
//
class ActivityTile : public QWidget
{
public:
	explicit ActivityTile(ActivityCard *card) :
		QWidget(card),
		m_card(card)
	{
		setFixedSize(Theme::px(52), Theme::px(52));
	}
protected:
	void paintEvent(QPaintEvent *event) override
	{
		Q_UNUSED(event);
		const Theme::Palette &c = Theme::colors();
		QPainter p(this);
		p.setRenderHint(QPainter::Antialiasing);
		p.setPen(Qt::NoPen);
		p.setBrush(c.softFill);
		p.drawRoundedRect(QRectF(rect()), Theme::px(14), Theme::px(14));

		// 30 x 38 in the design.
		qreal s = Theme::scale();
		QPointF o((width() - 30 * s) / 2, (height() - 38 * s) / 2);
		auto at = [&](qreal x, qreal y) { return QPointF(o.x() + x * s, o.y() + y * s); };
		p.setBrush(Qt::NoBrush);
		p.setPen(QPen(c.textSoft, 1.6 * s));
		p.drawRoundedRect(QRectF(at(10, 1), QSizeF(10 * s, 7 * s)), 1.5 * s, 1.5 * s);
		p.setPen(Qt::NoPen);
		p.setBrush(kSignetBody);
		p.drawRoundedRect(QRectF(at(3, 8), QSizeF(24 * s, 29 * s)), 6 * s, 6 * s);

		bool waiting = m_card->phase() == ActivityCard::Waiting;
		QColor tone = toneColor(m_card->tone());
		if (waiting) {
			qreal t = m_card->pulse();
			QColor ring = tone;
			ring.setAlphaF(qBound(0.0, 0.9 * (1 - t), 1.0));
			p.setBrush(Qt::NoBrush);
			p.setPen(QPen(ring, 2 * s));
			qreal r = 7 * s * (1 + 0.9 * t);
			p.drawEllipse(at(15, 24), r, r);
		}
		p.setPen(Qt::NoPen);
		p.setBrush(waiting ? tone : c.success);
		p.drawEllipse(at(15, 24), 4.6 * s, 4.6 * s);
	}
private:
	ActivityCard *m_card;
};

//
// The seconds left before the Signet stops waiting, in a ring that
// empties.
//
class ActivityRing : public QWidget
{
public:
	explicit ActivityRing(ActivityCard *card) :
		QWidget(card),
		m_card(card),
		m_total(10),
		m_left(10)
	{
		setFixedSize(Theme::px(36), Theme::px(36));
		setToolTip("Seconds left before the Signet stops waiting");
	}
	void setTotal(int seconds)
	{
		m_total = qMax(1, seconds);
		setLeft(seconds);
	}
	void setLeft(int seconds)
	{
		m_left = qBound(0, seconds, m_total);
		setAccessibleName(QString("%1 seconds left").arg(m_left));
		update();
	}
protected:
	void paintEvent(QPaintEvent *event) override
	{
		Q_UNUSED(event);
		const Theme::Palette &c = Theme::colors();
		QPainter p(this);
		p.setRenderHint(QPainter::Antialiasing);
		qreal w = 2.5 * Theme::scale();
		qreal in = w / 2 + 1;
		QRectF arc = QRectF(rect()).adjusted(in, in, -in, -in);
		p.setBrush(Qt::NoBrush);
		p.setPen(QPen(c.cardBorder, w));
		p.drawEllipse(arc);
		QPen pen(toneColor(m_card->tone()), w);
		pen.setCapStyle(Qt::RoundCap);
		p.setPen(pen);
		qreal part = m_left / (qreal)m_total;
		if (part > 0) {
			p.drawArc(arc, 90 * 16, (int)(-360 * 16 * part));
		}
		p.setPen(c.text);
		p.setFont(Theme::font(13, QFont::Bold));
		p.drawText(rect(), Qt::AlignCenter, QString::number(m_left));
	}
private:
	ActivityCard *m_card;
	int m_total;
	int m_left;
};

// ---- ActivityCard ----

ActivityCard::ActivityCard(Tone tone, QWidget *parent) :
	QWidget(parent),
	m_tone(tone),
	m_phase(Waiting)
{
	const Theme::Palette &c = Theme::colors();
	setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
	QHBoxLayout *l = new QHBoxLayout(this);
	l->setContentsMargins(Theme::px(16), Theme::px(14), Theme::px(16), Theme::px(14));
	l->setSpacing(Theme::px(16));

	m_tile = new ActivityTile(this);
	m_tile->setAccessibleName("Signet");
	l->addWidget(m_tile, 0, Qt::AlignVCenter);

	QVBoxLayout *words = new QVBoxLayout();
	words->setContentsMargins(0, 0, 0, 0);
	words->setSpacing(Theme::px(4));
	m_title = new QLabel();
	Theme::styleLabel(m_title, 15, 600, c.text);
	m_title->setTextFormat(Qt::PlainText);
	m_title->setWordWrap(true);
	words->addWidget(m_title);
	m_text = new QLabel();
	Theme::styleLabel(m_text, 13, 400, c.textSoft);
	m_text->setTextFormat(Qt::PlainText);
	m_text->setWordWrap(true);
	words->addWidget(m_text);
	m_barBox = new QWidget();
	QVBoxLayout *bl = new QVBoxLayout(m_barBox);
	bl->setContentsMargins(0, Theme::px(6), 0, 0);
	m_bar = new UnlockProgress();
	m_bar->setFixedHeight(Theme::px(6));
	bl->addWidget(m_bar);
	words->addWidget(m_barBox);
	l->addLayout(words, 1);

	m_ring = new ActivityRing(this);
	m_ring->hide();
	l->addWidget(m_ring, 0, Qt::AlignVCenter);

	m_button = new ThemeButton("Cancel", ThemeButton::Outline);
	m_button->setMetrics(36, 10, 13, 14);
	m_button->setHint("Esc");
	connect(m_button, SIGNAL(clicked()), this, SIGNAL(buttonClicked()));
	l->addWidget(m_button, 0, Qt::AlignVCenter);

	// Esc presses the button while it is shown (Cancel or Close).
	m_esc = new QShortcut(QKeySequence(Qt::Key_Escape), this);
	m_esc->setContext(Qt::WindowShortcut);
	connect(m_esc, &QShortcut::activated, this, [this]() {
		if (m_button->isVisible() && m_button->isEnabled()) {
			m_button->click();
		}
	});

	m_pulse = new QVariantAnimation(this);
	m_pulse->setStartValue(0.0);
	m_pulse->setEndValue(1.0);
	m_pulse->setDuration(1400);
	m_pulse->setLoopCount(-1);
	connect(m_pulse, &QVariantAnimation::valueChanged, m_tile, [this]() { m_tile->update(); });

	m_barBox->hide();
}

void ActivityCard::setPhase(Phase phase)
{
	m_phase = phase;
	if (phase != Waiting) {
		m_ring->hide();
	}
	if (phase == Waiting && isVisible()) {
		if (m_pulse->state() != QAbstractAnimation::Running) {
			m_pulse->start();
		}
	} else {
		m_pulse->stop();
	}
	m_tile->update();
	update();
}

qreal ActivityCard::pulse() const
{
	return m_pulse->state() == QAbstractAnimation::Running ? m_pulse->currentValue().toReal() : 0;
}

void ActivityCard::setTitle(const QString &title)
{
	m_title->setText(title);
	setAccessibleName(title);
}

void ActivityCard::setText(const QString &text)
{
	m_text->setText(text);
	setAccessibleDescription(text);
}

void ActivityCard::setBarVisible(bool visible)
{
	m_barBox->setVisible(visible);
}

void ActivityCard::setButton(const QString &text, bool visible)
{
	if (!text.isEmpty()) {
		m_button->setText(text);
	}
	m_button->setVisible(visible);
	m_esc->setEnabled(visible);
	if (visible) {
		m_button->setFocus();
	}
}

void ActivityCard::follow(ButtonWaitWidget *wait)
{
	m_ring->setTotal(wait->timeLeft());
	m_ring->show();
	ActivityRing *ring = m_ring;
	connect(wait, &ButtonWaitWidget::timeLeftChanged, m_ring, [ring](int seconds) { ring->setLeft(seconds); });
	connect(this, &ActivityCard::buttonClicked, wait, &ButtonWaitWidget::cancel);
}

void ActivityCard::paintEvent(QPaintEvent *event)
{
	Q_UNUSED(event);
	const Theme::Palette &c = Theme::colors();
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	p.setPen(QPen(Theme::mix(toneColor(m_tone), c.card, m_phase == Waiting ? 0.45 : 0.28), 1));
	p.setBrush(c.card);
	p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), Theme::px(14), Theme::px(14));
}

void ActivityCard::showEvent(QShowEvent *event)
{
	QWidget::showEvent(event);
	if (m_phase == Waiting && m_pulse->state() != QAbstractAnimation::Running) {
		m_pulse->start();
	}
}

void ActivityCard::hideEvent(QHideEvent *event)
{
	QWidget::hideEvent(event);
	m_pulse->stop();
}

// ---- DevicePage ----

using namespace PageUi;

namespace {

// The Signet next to the page title.
class IconTile : public QWidget
{
public:
	explicit IconTile(const QString &icon, QWidget *parent = nullptr) :
		QWidget(parent),
		m_icon(icon)
	{
		setFixedSize(Theme::px(56), Theme::px(56));
	}
protected:
	void paintEvent(QPaintEvent *event) override
	{
		Q_UNUSED(event);
		const Theme::Palette &c = Theme::colors();
		QPainter p(this);
		p.setRenderHint(QPainter::Antialiasing);
		p.setPen(QPen(c.panelBorder, 1));
		p.setBrush(c.field);
		p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), Theme::px(14), Theme::px(14));
		int size = Theme::px(28);
		p.drawPixmap(QPointF((width() - size) / 2.0, (height() - size) / 2.0), Theme::pixmap(m_icon, c.text, 28));
	}
private:
	QString m_icon;
};

// A green check when the backups are up to date, else an orange warning.
class StatusCircle : public QWidget
{
public:
	explicit StatusCircle(QWidget *parent = nullptr) :
		QWidget(parent),
		m_ok(true)
	{
		setFixedSize(Theme::px(44), Theme::px(44));
	}
	void setOk(bool ok)
	{
		m_ok = ok;
		update();
	}
protected:
	void paintEvent(QPaintEvent *event) override
	{
		Q_UNUSED(event);
		const Theme::Palette &c = Theme::colors();
		QColor color = m_ok ? c.success : c.warning;
		QPainter p(this);
		p.setRenderHint(QPainter::Antialiasing);
		p.setPen(Qt::NoPen);
		p.setBrush(Theme::mix(color, c.panel, 0.16));
		p.drawEllipse(QRectF(rect()));
		int size = Theme::px(22);
		p.drawPixmap(QPointF((width() - size) / 2.0, (height() - size) / 2.0 - (m_ok ? 0 : Theme::px(1))),
			     Theme::pixmap(m_ok ? "check" : "warning", color, 22));
	}
private:
	bool m_ok;
};

// A box set into the panel with a title and some text: where to keep
// backups.
class InfoTile : public QWidget
{
public:
	InfoTile(QLabel **title, QLabel **state, QLabel **text, QWidget *parent = nullptr) :
		QWidget(parent)
	{
		const Theme::Palette &c = Theme::colors();
		QVBoxLayout *l = new QVBoxLayout(this);
		l->setContentsMargins(Theme::px(16), Theme::px(14), Theme::px(16), Theme::px(14));
		l->setSpacing(Theme::px(6));
		QHBoxLayout *top = new QHBoxLayout();
		top->setSpacing(Theme::px(8));
		*title = makeLabel(QString(), 14, 600, c.text);
		top->addWidget(*title, 1);
		*state = makeLabel(QString(), 12, 600, c.textSoft, false);
		top->addWidget(*state, 0, Qt::AlignTop);
		l->addLayout(top);
		*text = makeLabel(QString(), 13, 400, c.textSoft);
		l->addWidget(*text);
		l->addStretch(1);
	}
protected:
	void paintEvent(QPaintEvent *event) override
	{
		Q_UNUSED(event);
		QPainter p(this);
		p.setRenderHint(QPainter::Antialiasing);
		p.setPen(Qt::NoPen);
		p.setBrush(Theme::colors().inset);
		p.drawRoundedRect(QRectF(rect()), Theme::px(14), Theme::px(14));
	}
};

}

DevicePage::DevicePage(MainWindow *mainWindow, QWidget *parent) :
	QWidget(parent),
	m_mainWindow(mainWindow),
	m_entryCount(-1),
	m_busy(false),
	m_importPassAction(nullptr),
	m_activeCard(nullptr)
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
	// "Device and backups"
	//
	QHBoxLayout *head = new QHBoxLayout();
	head->setSpacing(Theme::px(18));
	head->addWidget(new IconTile("device"), 0, Qt::AlignVCenter);
	QVBoxLayout *headWords = new QVBoxLayout();
	headWords->setSpacing(Theme::px(3));
	QLabel *title = makeLabel("Device and backups", 24, 700, c.text);
	headWords->addWidget(title);
	m_subtitle = makeLabel(QString(), 13, 400, c.textSoft);
	headWords->addWidget(m_subtitle);
	head->addLayout(headWords, 1);
	l->addLayout(head);

	//
	// Backups
	//
	Panel *backups = new Panel();
	QVBoxLayout *bl = new QVBoxLayout(backups);
	bl->setContentsMargins(Theme::px(24), Theme::px(22), Theme::px(24), Theme::px(22));
	bl->setSpacing(Theme::px(18));

	QHBoxLayout *btop = new QHBoxLayout();
	btop->setSpacing(Theme::px(16));
	m_backupState = new StatusCircle();
	btop->addWidget(m_backupState, 0, Qt::AlignVCenter);
	QVBoxLayout *bwords = new QVBoxLayout();
	bwords->setSpacing(Theme::px(3));
	m_backupTitle = makeLabel(QString(), 17, 700, c.text);
	bwords->addWidget(m_backupTitle);
	m_backupText = makeLabel(QString(), 13, 400, c.textSoft);
	bwords->addWidget(m_backupText);
	btop->addLayout(bwords, 1);
	m_backupButton = new ThemeButton("Back up now\u2026", ThemeButton::Primary);
	m_backupButton->setToolTip("Choose where to save a backup of this Signet, like a USB drive");
	m_backupButton->setIconName("download");
	m_backupButton->setMetrics(42, 11, 14, 18);
	connect(m_backupButton, SIGNAL(clicked()), this, SIGNAL(backupNow()));
	btop->addWidget(m_backupButton, 0, Qt::AlignVCenter);
	m_restoreButton = new ThemeButton("Restore from a backup\u2026", ThemeButton::Outline);
	m_restoreButton->setMetrics(42, 11, 14, 16);
	connect(m_restoreButton, SIGNAL(clicked()), this, SIGNAL(restore()));
	btop->addWidget(m_restoreButton, 0, Qt::AlignVCenter);
	bl->addLayout(btop);

	m_backupCard = new ActivityCard(ActivityCard::Accent);
	connect(m_backupCard, SIGNAL(buttonClicked()), this, SLOT(cardButtonClicked()));
	m_backupCard->hide();
	bl->addWidget(m_backupCard);

	// Seal backups: how new backup files are sealed (security review, A1).
	QWidget *sealRow = new QWidget();
	QHBoxLayout *sealLayout = new QHBoxLayout(sealRow);
	sealLayout->setContentsMargins(0, 0, 0, 0);
	sealLayout->setSpacing(Theme::px(14));
	QVBoxLayout *sealWords = new QVBoxLayout();
	sealWords->setSpacing(Theme::px(3));
	QHBoxLayout *sealTitleRow = new QHBoxLayout();
	sealTitleRow->setSpacing(Theme::px(8));
	QLabel *sealTitle = makeLabel("Seal backups", 14, 600, c.text, false);
	sealTitleRow->addWidget(sealTitle);
	m_sealBadge = new QLabel();
	m_sealBadge->setFixedHeight(Theme::px(22));
	sealTitleRow->addWidget(m_sealBadge, 0, Qt::AlignVCenter);
	sealTitleRow->addStretch(1);
	sealWords->addLayout(sealTitleRow);
	m_sealText = makeLabel(QString(), 13, 400, c.textSoft);
	sealWords->addWidget(m_sealText);
	sealLayout->addLayout(sealWords, 1);
	m_sealButton = rowButton("Set up\u2026");
	connect(m_sealButton, SIGNAL(clicked()), this, SIGNAL(sealBackups()));
	sealLayout->addWidget(m_sealButton, 0, Qt::AlignVCenter);
	m_actionButtons.append(m_sealButton);
	bl->addWidget(sealRow);

	// What to watch out for with backup files (security review, N10).
	QLabel *adviceTitle = nullptr;
	QLabel *adviceState = nullptr;
	QLabel *adviceText = nullptr;
	InfoTile *advice = new InfoTile(&adviceTitle, &adviceState, &adviceText);
	adviceTitle->setText("Keep backups somewhere safe");
	adviceState->hide();
	adviceText->setText(
		"A backup holds your whole vault. It is encrypted, but anyone who gets a copy can try to guess "
		"your master password on their own computer, as often as they like.\n\n"
		"\u2022 Don\u2019t save backups in a folder that syncs to the cloud. On Windows, OneDrive often "
		"syncs Documents; iCloud Drive, Dropbox and Google Drive do the same. A USB drive you keep "
		"unplugged, somewhere safe, is best.\n\n"
		"\u2022 The app never deletes old backups. Delete the ones you no longer need, above all any "
		"made before you turned on the YubiKey (they open with the password alone) or before you "
		"last refreshed its challenge.\n\n"
		"\u2022 Turn on disk encryption (BitLocker on Windows, FileVault on a Mac, LUKS on Linux) on "
		"the computer or drive that holds them.");
	bl->addWidget(advice);
	l->addWidget(backups);

	// A row of a panel: a title (and a badge), a line of text, a button on
	// the right and a thin line under it.
	auto addRow = [&](QVBoxLayout *into, const QString &rowTitle, const QString &text, QLabel **textOut,
			  QWidget *button, bool divider, QLabel *badge) -> SettingRow * {
		SettingRow *row = new SettingRow(divider);
		QHBoxLayout *rl = new QHBoxLayout(row);
		rl->setContentsMargins(0, Theme::px(14), 0, Theme::px(14));
		rl->setSpacing(Theme::px(14));
		QVBoxLayout *words = new QVBoxLayout();
		words->setSpacing(Theme::px(3));
		QLabel *t = makeLabel(rowTitle, 14, 600, c.text);
		if (badge) {
			QHBoxLayout *tl = new QHBoxLayout();
			tl->setSpacing(Theme::px(8));
			t->setWordWrap(false);
			tl->addWidget(t);
			tl->addWidget(badge, 0, Qt::AlignVCenter);
			tl->addStretch(1);
			words->addLayout(tl);
		} else {
			words->addWidget(t);
		}
		QLabel *rowText = makeLabel(text, 13, 400, c.textSoft);
		words->addWidget(rowText);
		rl->addLayout(words, 1);
		if (button) {
			rl->addWidget(button, 0, Qt::AlignVCenter);
			m_actionButtons.append(button);
		}
		if (textOut) {
			*textOut = rowText;
		}
		into->addWidget(row);
		return row;
	};

	ResponsiveRow *pair = new ResponsiveRow(380, 18, 22);

	//
	// How you unlock
	//
	Panel *unlock = new Panel();
	QVBoxLayout *ul = new QVBoxLayout(unlock);
	ul->setContentsMargins(Theme::px(22), Theme::px(20), Theme::px(22), Theme::px(8));
	ul->setSpacing(0);
	ul->addWidget(sectionTitle("How you unlock", c.text));
	ul->addSpacing(Theme::px(6));

	ThemeButton *changePassword = rowButton("Change\u2026");
	changePassword->setToolTip("Change the master password");
	connect(changePassword, SIGNAL(clicked()), this, SIGNAL(changePassword()));
	addRow(ul, "Master password", "Asked for every time you unlock.", nullptr, changePassword, true, nullptr);

	m_yubiKeyBadge = new QLabel();
	m_yubiKeyBadge->setFixedHeight(Theme::px(22));
	m_yubiKeyButton = rowButton("Manage\u2026");
	connect(m_yubiKeyButton, SIGNAL(clicked()), this, SIGNAL(manageYubiKey()));
	m_yubiKeyRow = addRow(ul, "YubiKey", QString(), &m_yubiKeyText, m_yubiKeyButton, true, m_yubiKeyBadge);

	// Refresh the YubiKey challenge: how often, and now.
	SettingRow *refreshRow = new SettingRow(true);
	m_refreshRow = refreshRow;
	QVBoxLayout *rr = new QVBoxLayout(refreshRow);
	rr->setContentsMargins(0, Theme::px(14), 0, Theme::px(14));
	rr->setSpacing(Theme::px(10));
	QWidget *refreshWords = new QWidget();
	QVBoxLayout *rw = new QVBoxLayout(refreshWords);
	rw->setContentsMargins(0, 0, 0, 0);
	rw->setSpacing(Theme::px(3));
	rw->addWidget(makeLabel("Refresh the YubiKey challenge", 14, 600, c.text));
	m_refreshText = makeLabel(QString(), 13, 400, c.textSoft);
	rw->addWidget(m_refreshText);
	QWidget *refreshButtons = new QWidget();
	QHBoxLayout *rb = new QHBoxLayout(refreshButtons);
	rb->setContentsMargins(0, 0, 0, 0);
	rb->setSpacing(Theme::px(12));
	m_refreshChoice = rowButton(QString());
	m_refreshChoice->setTrailingIcon("chevron");
	m_refreshChoice->setToolTip("How often you're asked to refresh it");
	connect(m_refreshChoice, SIGNAL(clicked()), this, SLOT(showRefreshMenu()));
	rb->addWidget(m_refreshChoice);
	m_actionButtons.append(m_refreshChoice);
	ThemeButton *refreshNow = rowButton("Refresh now\u2026");
	refreshNow->setMetrics(36, 10, 13, 13);
	connect(refreshNow, SIGNAL(clicked()), this, SIGNAL(refreshChallenge()));
	rb->addWidget(refreshNow);
	m_actionButtons.append(refreshNow);
	rr->addWidget(new WrapRow(refreshWords, refreshButtons, 220));
	rr->addWidget(makeLabel("When it\u2019s due, you\u2019re asked right after unlocking: touch your YubiKey once, "
				"then hold the Signet\u2019s button.", 12, 400, c.textSoft));
	ul->addWidget(refreshRow);

	// What to do without the YubiKey.
	QWidget *recovery = new QWidget();
	m_recoveryRow = recovery;
	QHBoxLayout *rcl = new QHBoxLayout(recovery);
	rcl->setContentsMargins(0, Theme::px(14), 0, Theme::px(14));
	rcl->setSpacing(Theme::px(12));
	rcl->addWidget(iconLabel("info", c.textSoft, 18), 0, Qt::AlignTop);
	rcl->addWidget(makeLabel("Lost the YubiKey? Your recovery secret opens the Signet instead. Keep the copy "
				 "you wrote down somewhere safe.", 13, 400, c.textSoft), 1);
	ul->addWidget(recovery);
	pair->addWidget(unlock);

	//
	// Bring passwords in or take them out
	//
	Panel *move = new Panel();
	QVBoxLayout *ml = new QVBoxLayout(move);
	ml->setContentsMargins(Theme::px(22), Theme::px(20), Theme::px(22), Theme::px(8));
	ml->setSpacing(0);
	ml->addWidget(sectionTitle("Bring passwords in or take them out", c.text));
	ml->addSpacing(Theme::px(6));

	m_importButton = rowButton("Import from");
	m_importButton->setTrailingIcon("chevron");
	connect(m_importButton, SIGNAL(clicked()), this, SLOT(showImportMenu()));
	addRow(ml, "Import", "From a KeePass file, a pass folder (Mac and Linux) or a CSV file.", nullptr,
	       m_importButton, true, nullptr);
	m_importMenu = new QMenu(this);
	QAction *keePass = m_importMenu->addAction("KeePass file (.kdbx)\u2026");
	connect(keePass, SIGNAL(triggered(bool)), this, SIGNAL(importKeePass()));
#ifdef Q_OS_UNIX
	m_importPassAction = m_importMenu->addAction("pass folder\u2026");
	connect(m_importPassAction, SIGNAL(triggered(bool)), this, SIGNAL(importPass()));
#endif
	QAction *csv = m_importMenu->addAction("CSV file\u2026");
	connect(csv, SIGNAL(triggered(bool)), this, SIGNAL(importCSV()));

	m_exportButton = rowButton("Export\u2026");
	connect(m_exportButton, SIGNAL(clicked()), this, SIGNAL(exportCSV()));
	QLabel *exportText = nullptr;
	m_exportRow = addRow(ml, "Export to a CSV file", "A CSV file is not encrypted. Delete it once you\u2019re done "
			     "with it.", &exportText, m_exportButton, false, nullptr);
	Theme::styleLabel(exportText, 13, 400, c.warning);

	// "Hold the button", "Exporting" and "Exported to ..." go here.
	m_exportCardBox = new QWidget();
	QVBoxLayout *eb = new QVBoxLayout(m_exportCardBox);
	eb->setContentsMargins(0, Theme::px(2), 0, Theme::px(14));
	m_exportCard = new ActivityCard(ActivityCard::Accent);
	connect(m_exportCard, SIGNAL(buttonClicked()), this, SLOT(cardButtonClicked()));
	eb->addWidget(m_exportCard);
	m_exportCardBox->hide();
	ml->addWidget(m_exportCardBox);

	ThemeButton *slotsButton = rowButton("Manage\u2026");
	slotsButton->setToolTip("Manage the password slots");
	connect(slotsButton, SIGNAL(clicked()), this, SIGNAL(passwordSlots()));
	m_slotsRow = addRow(ml, "Password slots", "Passwords kept in the Signet\u2019s own slots, which it can type "
			    "without this app.", nullptr, slotsButton, false, nullptr);
	m_slotsRow->hide();
	pair->addWidget(move);
	l->addWidget(pair);

	//
	// Erase the Signet
	//
	Panel *danger = new Panel(true);
	QVBoxLayout *dl = new QVBoxLayout(danger);
	dl->setContentsMargins(Theme::px(22), Theme::px(20), Theme::px(22), Theme::px(8));
	dl->setSpacing(0);
	dl->addWidget(sectionTitle("Erase the Signet", c.danger));
	dl->addSpacing(Theme::px(4));
	dl->addWidget(makeLabel("Both erase every entry on the device and can\u2019t be undone. Each one asks you to "
				"confirm first.", 13, 400, c.textSoft));
	ResponsiveRow *erase = new ResponsiveRow(320, 28, 0);
	auto dangerRow = [&](const QString &rowTitle, const QString &text, const QString &button, const char *signal,
			     const QString &tip) {
		QWidget *row = new QWidget();
		QHBoxLayout *rl = new QHBoxLayout(row);
		rl->setContentsMargins(0, Theme::px(16), 0, Theme::px(16));
		rl->setSpacing(Theme::px(14));
		QVBoxLayout *words = new QVBoxLayout();
		words->setSpacing(Theme::px(3));
		words->addWidget(makeLabel(rowTitle, 14, 600, c.text));
		words->addWidget(makeLabel(text, 13, 400, c.textSoft));
		rl->addLayout(words, 1);
		ThemeButton *b = rowButton(button, ThemeButton::Danger);
		b->setToolTip(tip);
		b->setAccessibleName(tip);
		connect(b, SIGNAL(clicked()), this, signal);
		rl->addWidget(b, 0, Qt::AlignVCenter);
		m_actionButtons.append(b);
		erase->addWidget(row);
	};
	dangerRow("Reset", "Erase everything and start over with a new master password.", "Reset\u2026",
		  SIGNAL(resetRequested()), "Reset the Signet");
	dangerRow("Wipe", "Erase everything and leave the Signet empty.", "Wipe\u2026",
		  SIGNAL(wipeRequested()), "Wipe the Signet");
	dl->addWidget(erase);
	l->addWidget(danger);
	l->addStretch(1);

	m_actionButtons << m_backupButton << m_restoreButton;

	m_scroll->setWidget(content);
	// setWidget() turns this on; the page paints its own background.
	content->setAutoFillBackground(false);
	m_scroll->viewport()->setAutoFillBackground(false);

	m_laterTimer.setSingleShot(true);
	m_laterTimer.setInterval(1200);
	connect(&m_laterTimer, SIGNAL(timeout()), this, SLOT(showLaterText()));
	// The badges mix their color into the panel's: set them again.
	connect(Theme::Notifier::get(), &Theme::Notifier::changed, this, &DevicePage::refresh);

	refresh();
}

void DevicePage::paintEvent(QPaintEvent *event)
{
	Q_UNUSED(event);
	QPainter p(this);
	p.fillRect(rect(), Theme::colors().window);
}

ActivityCard *DevicePage::card(Activity activity) const
{
	return activity == Export ? m_exportCard : m_backupCard;
}

void DevicePage::setEntryCount(int count)
{
	m_entryCount = count;
	refresh();
}

void DevicePage::refresh()
{
	const Theme::Palette &c = Theme::colors();
	localSettings *s = m_mainWindow->getSettings();
	QDate today = QDate::currentDate();

	// The Signet HC is shown as plain "Signet" too.
	QString device = "Signet";
	if (m_entryCount >= 0) {
		m_subtitle->setText(QString("%1, connected by USB \u00B7 %2 %3 \u00B7 unlocked")
				    .arg(device).arg(m_entryCount).arg(m_entryCount == 1 ? "entry" : "entries"));
	} else {
		m_subtitle->setText(device + ", connected by USB \u00B7 unlocked");
	}

	//
	// Backups
	//
	bool supported = m_mainWindow->backupRestoreSupported();
	QString where;
	QDateTime last = m_mainWindow->lastBackup(&where);
	// Shown as up to date for 30 days after a backup.
	const int interval = 30;
	bool upToDate = supported && last.isValid() && last.date().daysTo(today) < interval;
	static_cast<StatusCircle *>(m_backupState)->setOk(upToDate);
	if (last.isValid()) {
		m_backupTitle->setText("Backed up " + agoText(last));
	} else {
		m_backupTitle->setText("No backup yet");
	}
	if (!supported) {
		m_backupText->setText("This Signet\u2019s firmware is too old for backups from this app.");
	} else if (!last.isValid()) {
		m_backupText->setText("Back up now, so you can get your entries back if this Signet is ever lost "
				      "or broken.");
	} else {
		m_backupText->setText(dateText(last) + (where.isEmpty() ? QString() : ", to " + where));
	}
	m_backupState->setAccessibleName(m_backupTitle->text());

	bool sealWarn = false;
	bool sealOn = s->backupSeal.mode != BackupSeal::MODE_OFF;
	QString sealState = SealBackupsDialog::stateText(s->backupSeal, !s->backupSealDamaged.isEmpty(), &sealWarn);
	if (!sealOn && !sealWarn) {
		sealState = "Lock new backup files to your YubiKey or a backup code, so a copy is no use on its own.";
	}
	m_sealText->setText(sealState);
	Theme::styleLabel(m_sealText, 13, 400, sealWarn ? c.warning : c.textSoft);
	if (sealWarn) {
		m_sealBadge->setText("Set up again");
		styleBadge(m_sealBadge, c.warning);
	} else if (sealOn) {
		m_sealBadge->setText(s->backupSeal.mode == BackupSeal::MODE_YUBIKEY ? "On \u00B7 YubiKey" : "On \u00B7 code");
		styleBadge(m_sealBadge, c.success);
	} else {
		m_sealBadge->setText("Off");
		styleBadge(m_sealBadge, c.textSoft);
	}
	m_sealButton->setText(sealOn || sealWarn ? "Change\u2026" : "Set up\u2026");
	m_sealButton->setToolTip("Seal new backups with your YubiKey or a backup code");

	//
	// How you unlock
	//
	HwKey::ScryptParams scrypt;
	HwKey::Config cfg;
	bool yubiKey = HwKey::parseHashfn(SignetApplication::get()->getHashfn(), scrypt, cfg) && cfg.required;
	if (yubiKey) {
		m_yubiKeyBadge->setText(cfg.slot > 0 ? QString("On \u00B7 slot %1").arg(cfg.slot) : QString("On"));
		styleBadge(m_yubiKeyBadge, c.success);
		m_yubiKeyText->setText("Touched on every unlock, after the password.");
		m_yubiKeyButton->setText("Manage\u2026");
		m_yubiKeyButton->setToolTip("Change or turn off the YubiKey");
	} else {
		m_yubiKeyBadge->setText("Off");
		styleBadge(m_yubiKeyBadge, c.textSoft);
		m_yubiKeyText->setText("Add one, and unlocking also needs a touch of your YubiKey.");
		m_yubiKeyButton->setText("Set up\u2026");
		m_yubiKeyButton->setToolTip("Set up a YubiKey for unlocking");
	}
	static_cast<SettingRow *>(m_yubiKeyRow)->setDivider(yubiKey);
	m_refreshRow->setVisible(yubiKey);
	m_recoveryRow->setVisible(yubiKey);
	if (s->lastChallengeRefresh.isValid()) {
		m_refreshText->setText("Last done " + dateText(s->lastChallengeRefresh) + ".");
	} else {
		m_refreshText->setText("Not done from this computer yet.");
	}
	int days = s->challengeRefreshDays;
	QString choice;
	if (days <= 0) {
		choice = "Never";
	} else if (days == 365) {
		choice = "Every year";
	} else {
		choice = QString("Every %1").arg(daysText(days));
	}
	m_refreshChoice->setText(choice);
	m_refreshChoice->setAccessibleName("Refresh the YubiKey challenge: " + choice);

	//
	// Bring passwords in or take them out
	//
	bool hasSlots = m_mainWindow->passwordSlotsSupported();
	m_slotsRow->setVisible(hasSlots);
	static_cast<SettingRow *>(m_exportRow)->setDivider(hasSlots);

	setBusy(m_busy);
}

void DevicePage::setBusy(bool busy)
{
	bool changed = busy != m_busy;
	m_busy = busy;
	for (QWidget *w : m_actionButtons) {
		w->setEnabled(!busy);
	}
	// Backups need firmware that has them.
	bool supported = m_mainWindow->backupRestoreSupported();
	m_backupButton->setEnabled(!busy && supported);
	m_restoreButton->setEnabled(!busy && supported);
	if (changed) {
		emit busyChanged(busy);
	}
}

void DevicePage::showImportMenu()
{
	if (m_importPassAction) {
		bool found = m_mainWindow->passDatabaseFound();
		m_importPassAction->setEnabled(found);
		m_importPassAction->setToolTip(found ? QString() : QString("No pass folder was found on this computer"));
	}
	m_importMenu->exec(m_importButton->mapToGlobal(QPoint(0, m_importButton->height() + Theme::px(4))));
}

void DevicePage::showRefreshMenu()
{
	int current = m_mainWindow->getSettings()->challengeRefreshDays;
	QMenu menu(this);
	QActionGroup group(&menu);
	QList<int> choices;
	choices << 0 << 30 << 90 << 365;
	if (current > 0 && !choices.contains(current)) {
		choices.append(current);
	}
	for (int days : choices) {
		QString text;
		if (days == 0) {
			text = "Never";
		} else if (days == 365) {
			text = "Every year";
		} else {
			text = QString("Every %1").arg(daysText(days));
		}
		QAction *a = menu.addAction(text);
		a->setCheckable(true);
		a->setChecked(days == current || (days == 0 && current <= 0));
		a->setData(QVariant(days));
		group.addAction(a);
	}
	QAction *chosen = menu.exec(m_refreshChoice->mapToGlobal(QPoint(0, m_refreshChoice->height() + Theme::px(4))));
	if (!chosen) {
		return;
	}
	int days = chosen->data().toInt();
	if (days != current) {
		emit challengeDaysChanged(days);
		refresh();
	}
}

ButtonWaitWidget *DevicePage::beginWait(Activity activity, const QString &action, bool longPress,
					const QString &text)
{
	endWait();
	m_laterTimer.stop();
	ActivityCard *cd = card(activity);
	if (m_activeCard && m_activeCard != cd) {
		m_activeCard->hide();
	}
	// Kept hidden: the card shows its seconds and its Cancel button.
	m_wait = new ButtonWaitWidget(action, longPress, this);
	m_wait->hide();
	m_activeCard = cd;
	cd->setPhase(ActivityCard::Waiting);
	cd->setTitle(m_wait->title());
	cd->setText(text);
	cd->setBarVisible(false);
	cd->follow(m_wait);
	m_exportCardBox->setVisible(activity == Export);
	cd->show();
	cd->setButton("Cancel", true);
	setBusy(true);
	QTimer::singleShot(0, this, [this, cd]() {
		if (cd->isVisible()) {
			m_scroll->ensureWidgetVisible(cd, 0, Theme::px(24));
		}
	});
	return m_wait;
}

void DevicePage::endWait()
{
	if (m_wait) {
		m_wait->deleteLater();
		m_wait = nullptr;
	}
	// Canceled, or the Signet stopped waiting. (When the press was taken,
	// startWork() shows the card again right away.)
	if (m_activeCard && m_activeCard->phase() == ActivityCard::Waiting) {
		m_activeCard->hide();
		if (m_activeCard == m_exportCard) {
			m_exportCardBox->hide();
		}
		m_activeCard = nullptr;
		setBusy(false);
	}
}

UnlockProgress *DevicePage::startWork(Activity activity, const QString &title, const QString &text)
{
	ActivityCard *cd = card(activity);
	if (m_activeCard && m_activeCard != cd) {
		m_activeCard->hide();
	}
	m_activeCard = cd;
	cd->setPhase(ActivityCard::Working);
	cd->setTitle("Got it. You can let go now.");
	cd->setText(activity == Backup ? "Starting the backup\u2026" : "Starting the export\u2026");
	cd->setBarVisible(false);
	cd->setButton(QString(), false);
	cd->bar()->setRange(0, 1);
	cd->bar()->setValue(0);
	m_exportCardBox->setVisible(activity == Export);
	cd->show();
	setBusy(true);
	m_laterTitle = title;
	m_laterText = text;
	m_laterTimer.start();
	return cd->bar();
}

void DevicePage::showLaterText()
{
	if (!m_activeCard || m_activeCard->phase() != ActivityCard::Working) {
		return;
	}
	m_activeCard->setTitle(m_laterTitle);
	m_activeCard->setText(m_laterText);
	m_activeCard->setBarVisible(true);
}

void DevicePage::showDone(Activity activity, const QString &title, const QString &text)
{
	m_laterTimer.stop();
	ActivityCard *cd = card(activity);
	if (m_activeCard && m_activeCard != cd) {
		m_activeCard->hide();
	}
	m_activeCard = cd;
	cd->setPhase(ActivityCard::Done);
	cd->setTitle(title);
	cd->setText(text);
	cd->setBarVisible(false);
	m_exportCardBox->setVisible(activity == Export);
	cd->show();
	cd->setButton("Close", true);
	setBusy(false);
	QTimer::singleShot(0, this, [this, cd]() {
		if (cd->isVisible()) {
			m_scroll->ensureWidgetVisible(cd, 0, Theme::px(24));
		}
	});
}

void DevicePage::finishWork()
{
	m_laterTimer.stop();
	if (m_activeCard) {
		m_activeCard->hide();
		m_activeCard = nullptr;
	}
	m_exportCardBox->hide();
	setBusy(false);
	refresh();
}

void DevicePage::cardButtonClicked()
{
	// Cancel goes to the button wait (see ActivityCard::follow); Close
	// hides the card.
	if (m_activeCard && m_activeCard->phase() == ActivityCard::Done) {
		ActivityCard *cd = m_activeCard;
		bool hadFocus = cd->isAncestorOf(QApplication::focusWidget());
		finishWork();
		if (hadFocus) {
			(cd == m_exportCard ? m_exportButton : m_backupButton)->setFocus();
		}
	}
}

QString DevicePage::agoText(const QDateTime &when)
{
	if (!when.isValid()) {
		return QString();
	}
	QDateTime now = QDateTime::currentDateTime();
	qint64 secs = when.secsTo(now);
	if (secs >= 0 && secs < 120) {
		return "just now";
	}
	int days = when.date().daysTo(now.date());
	if (days <= 0) {
		return "today";
	} else if (days == 1) {
		return "yesterday";
	}
	return QString("%1 days ago").arg(days);
}

QString DevicePage::dateText(const QDateTime &when)
{
	return QLocale().toString(when.date(), "dddd d MMMM yyyy");
}

QString DevicePage::folderText(const QString &path)
{
	QString clean = QDir::cleanPath(path);
#ifdef Q_OS_WIN
	Qt::CaseSensitivity cs = Qt::CaseInsensitive;
#else
	Qt::CaseSensitivity cs = Qt::CaseSensitive;
#endif
	auto under = [&](const QString &base, const QString &name, QString *out) {
		if (base.isEmpty() || base == "/") {
			return false;
		}
		if (clean.compare(base, cs) == 0) {
			*out = name;
			return true;
		}
		if (!clean.startsWith(base + "/", cs)) {
			return false;
		}
		QStringList parts;
		parts << name;
		for (const QString &part : clean.mid(base.length() + 1).split('/')) {
			if (!part.isEmpty()) {
				parts << part;
			}
		}
		*out = parts.join(" \u203A ");
		return true;
	};
	QString out;
	QString docs = QDir::cleanPath(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
	QString home = QDir::cleanPath(QDir::homePath());
	if ((docs != home && under(docs, "Documents", &out)) || under(home, "Home", &out)) {
		return out;
	}
	return QDir::toNativeSeparators(clean);
}

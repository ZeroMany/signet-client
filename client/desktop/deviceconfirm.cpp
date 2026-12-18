#include "deviceconfirm.h"

#include "buttonwaitwidget.h"
#include "devicepage.h"
#include "theme.h"
#include "themebutton.h"
#include "unlockpage.h"

#include <QApplication>
#include <QBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QTimer>

//
// "I understand that everything on this Signet will be erased." A tick
// box in the new look, with text that wraps.
//
class TickBox : public QAbstractButton
{
public:
	explicit TickBox(const QString &text, QWidget *parent = nullptr) :
		QAbstractButton(parent),
		m_hover(false)
	{
		setText(text);
		setCheckable(true);
		setCursor(Qt::PointingHandCursor);
		setFocusPolicy(Qt::StrongFocus);
		QSizePolicy sp(QSizePolicy::Expanding, QSizePolicy::Preferred);
		sp.setHeightForWidth(true);
		setSizePolicy(sp);
	}
	bool hasHeightForWidth() const override
	{
		return true;
	}
	int heightForWidth(int w) const override
	{
		QFontMetrics fm(Theme::font(14));
		QRect r = fm.boundingRect(QRect(0, 0, qMax(1, w - textLeft()), 10000), Qt::TextWordWrap, text());
		return qMax(r.height(), Theme::px(20)) + Theme::px(2);
	}
	QSize sizeHint() const override
	{
		int w = Theme::px(480);
		return QSize(w, heightForWidth(w));
	}
	QSize minimumSizeHint() const override
	{
		return QSize(Theme::px(160), Theme::px(22));
	}
protected:
	int textLeft() const
	{
		return Theme::px(18 + 10);
	}
	void enterEvent(QEnterEvent *event) override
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
	void paintEvent(QPaintEvent *event) override
	{
		Q_UNUSED(event);
		const Theme::Palette &c = Theme::colors();
		QPainter p(this);
		p.setRenderHint(QPainter::Antialiasing);
		QRectF box(0.5, Theme::px(1) + 0.5, Theme::px(18) - 1, Theme::px(18) - 1);
		if (isChecked()) {
			p.setPen(Qt::NoPen);
			p.setBrush(c.danger);
			p.drawRoundedRect(box, Theme::px(4), Theme::px(4));
			int size = Theme::px(14);
			p.drawPixmap(QPointF(box.center().x() - size / 2.0, box.center().y() - size / 2.0),
				     Theme::pixmap("check", c.panel, 14));
		} else {
			p.setPen(QPen(m_hover ? c.textSoft : c.buttonBorder, 1.5));
			p.setBrush(c.field);
			p.drawRoundedRect(box, Theme::px(4), Theme::px(4));
		}
		if (hasFocus()) {
			p.setPen(QPen(Theme::accent(), 2));
			p.setBrush(Qt::NoBrush);
			p.drawRoundedRect(box.adjusted(-2.5, -2.5, 2.5, 2.5), Theme::px(6), Theme::px(6));
		}
		p.setFont(Theme::font(14));
		p.setPen(c.text);
		p.drawText(QRect(textLeft(), 0, width() - textLeft(), height()), Qt::TextWordWrap | Qt::AlignLeft | Qt::AlignTop,
			   text());
	}
	void keyPressEvent(QKeyEvent *event) override
	{
		// Enter belongs to the dialog (the red button), not the box.
		if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
			event->ignore();
			return;
		}
		QAbstractButton::keyPressEvent(event);
	}
private:
	bool m_hover;
};

namespace {

QLabel *makeLabel(const QString &text, qreal size, int weight, const QColor &color, bool wrap = true)
{
	QLabel *l = new QLabel(text);
	Theme::styleLabel(l, size, weight, color);
	l->setTextFormat(Qt::PlainText);
	l->setWordWrap(wrap);
	return l;
}

QLabel *iconLabel(const QString &icon, const QColor &color, int size)
{
	QLabel *l = new QLabel();
	Theme::setIconPixmap(l, icon, color, size);
	l->setFixedSize(Theme::px(size), Theme::px(size));
	return l;
}

// The card in the middle of the dimmed window.
class ConfirmCard : public QWidget
{
public:
	explicit ConfirmCard(QWidget *parent) : QWidget(parent)
	{
	}
protected:
	void paintEvent(QPaintEvent *event) override
	{
		Q_UNUSED(event);
		const Theme::Palette &c = Theme::colors();
		QPainter p(this);
		p.setRenderHint(QPainter::Antialiasing);
		p.setPen(QPen(Theme::mix(c.danger, c.panel, 0.25), 1));
		p.setBrush(c.panel);
		p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), Theme::px(20), Theme::px(20));
	}
};

// The round red mark next to the heading.
class WarningMark : public QWidget
{
public:
	explicit WarningMark(QWidget *parent = nullptr) : QWidget(parent)
	{
		setFixedSize(Theme::px(46), Theme::px(46));
	}
protected:
	void paintEvent(QPaintEvent *event) override
	{
		Q_UNUSED(event);
		const Theme::Palette &c = Theme::colors();
		QPainter p(this);
		p.setRenderHint(QPainter::Antialiasing);
		p.setPen(Qt::NoPen);
		p.setBrush(Theme::mix(c.danger, c.panel, 0.16));
		p.drawEllipse(QRectF(rect()));
		int size = Theme::px(22);
		p.drawPixmap(QPointF((width() - size) / 2.0, (height() - size) / 2.0 - Theme::px(1)),
			     Theme::pixmap("warning", c.danger, 22));
	}
};

// The gray box: "This can't be undone." and the last backup.
class NoteBox : public QWidget
{
public:
	explicit NoteBox(QWidget *parent = nullptr) : QWidget(parent)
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

QString allEntries(int count)
{
	if (count < 0) {
		return "every entry";
	} else if (count == 0) {
		return "everything";
	} else if (count == 1) {
		return "the one entry";
	}
	return QString("all %1 entries").arg(count);
}

}

DeviceConfirm::DeviceConfirm(Kind kind, QWidget *window) :
	QWidget(window),
	m_kind(kind),
	m_entryCount(-1)
{
	const Theme::Palette &c = Theme::colors();
	setAttribute(Qt::WA_NoMousePropagation);
	setFocusPolicy(Qt::StrongFocus);
	window->installEventFilter(this);

	m_card = new ConfirmCard(this);
	// Its size follows what it holds (see eventFilter).
	m_card->installEventFilter(this);
	QVBoxLayout *l = new QVBoxLayout(m_card);
	l->setContentsMargins(Theme::px(26), Theme::px(26), Theme::px(26), Theme::px(22));
	l->setSpacing(Theme::px(18));

	QHBoxLayout *head = new QHBoxLayout();
	head->setSpacing(Theme::px(14));
	head->addWidget(new WarningMark(), 0, Qt::AlignVCenter);
	m_heading = makeLabel(QString(), 21, 700, c.text);
	head->addWidget(m_heading, 1, Qt::AlignVCenter);
	l->addLayout(head);

	//
	// Asking
	//
	m_ask = new QWidget();
	QVBoxLayout *al = new QVBoxLayout(m_ask);
	al->setContentsMargins(0, 0, 0, 0);
	al->setSpacing(Theme::px(16));
	m_desc = makeLabel(QString(), 14, 400, c.buttonText);
	al->addWidget(m_desc);

	NoteBox *note = new NoteBox();
	QVBoxLayout *nl = new QVBoxLayout(note);
	nl->setContentsMargins(Theme::px(16), Theme::px(14), Theme::px(16), Theme::px(14));
	nl->setSpacing(Theme::px(8));
	QHBoxLayout *n1 = new QHBoxLayout();
	n1->setSpacing(Theme::px(10));
	n1->addWidget(iconLabel("close", c.danger, 15), 0, Qt::AlignVCenter);
	n1->addWidget(makeLabel("This can\u2019t be undone.", 13, 600, c.danger), 1);
	nl->addLayout(n1);
	QHBoxLayout *n2 = new QHBoxLayout();
	n2->setSpacing(Theme::px(10));
	n2->addWidget(iconLabel("download", c.textSoft, 15), 0, Qt::AlignVCenter);
	m_backupLabel = makeLabel(QString(), 13, 400, c.buttonText);
	n2->addWidget(m_backupLabel, 1);
	m_backupLink = new LinkButton("Back up first");
	connect(m_backupLink, SIGNAL(clicked()), this, SIGNAL(backupFirst()));
	n2->addWidget(m_backupLink, 0, Qt::AlignVCenter);
	nl->addLayout(n2);
	al->addWidget(note);

	m_tick = new TickBox(kind == Restore ?
			     "I understand that what\u2019s on this Signet now will be replaced." :
			     "I understand that everything on this Signet will be erased.");
	connect(m_tick, SIGNAL(toggled(bool)), this, SLOT(updateGo()));
	al->addWidget(m_tick);

	m_wordBox = new QWidget();
	QVBoxLayout *wl = new QVBoxLayout(m_wordBox);
	wl->setContentsMargins(0, 0, 0, 0);
	wl->setSpacing(Theme::px(7));
	QLabel *wordLabel = makeLabel(QString("Type %1 to confirm").arg(word()), 13, 600, c.buttonText);
	wl->addWidget(wordLabel);
	m_word = new UnlockField(UnlockField::Code);
	m_word->setFixedHeight(Theme::px(44));
	m_word->edit()->setPlaceholderText(word());
	m_word->edit()->setAccessibleName(wordLabel->text());
	m_word->edit()->setMaxLength(12);
	QFont wf = m_word->edit()->font();
	wf.setLetterSpacing(QFont::PercentageSpacing, 108);
	m_word->edit()->setFont(wf);
	connect(m_word->edit(), SIGNAL(textChanged(QString)), this, SLOT(updateGo()));
	wl->addWidget(m_word);
	m_wordBox->setVisible(kind != Restore);
	al->addWidget(m_wordBox);

	QHBoxLayout *buttons = new QHBoxLayout();
	buttons->setSpacing(Theme::px(10));
	buttons->addStretch(1);
	m_keep = new ThemeButton("Keep my data", ThemeButton::Soft);
	m_keep->setMetrics(42, 11, 14, 18);
	connect(m_keep, SIGNAL(clicked()), this, SIGNAL(closeRequested()));
	buttons->addWidget(m_keep);
	m_go = new ThemeButton(kind == Wipe ? "Wipe the Signet" : (kind == Reset ? "Reset the Signet" : "Restore the backup"),
			       kind == Restore ? ThemeButton::Primary : ThemeButton::DangerPrimary);
	m_go->setMetrics(42, 11, 14, 18);
	connect(m_go, SIGNAL(clicked()), this, SLOT(go()));
	buttons->addWidget(m_go);
	al->addSpacing(Theme::px(4));
	al->addLayout(buttons);
	l->addWidget(m_ask);

	//
	// Holding the button
	//
	m_hold = new QWidget();
	QVBoxLayout *hl = new QVBoxLayout(m_hold);
	hl->setContentsMargins(0, 0, 0, 0);
	hl->setSpacing(Theme::px(16));
	m_holdCard = new ActivityCard(kind == Restore ? ActivityCard::Accent : ActivityCard::Danger);
	hl->addWidget(m_holdCard);
	QHBoxLayout *hb = new QHBoxLayout();
	hb->addStretch(1);
	m_cancel = new ThemeButton("Cancel", ThemeButton::Soft);
	m_cancel->setMetrics(42, 11, 14, 18);
	m_cancel->setHint("Esc");
	connect(m_cancel, SIGNAL(clicked()), this, SLOT(cancelWait()));
	hb->addWidget(m_cancel);
	hl->addLayout(hb);
	m_hold->hide();
	l->addWidget(m_hold);

	m_card->setAccessibleName("Confirm");
	updateTexts();
	updateGo();
	setGeometry(window->rect());
	placeCard();
}

QString DeviceConfirm::word() const
{
	return m_kind == Reset ? "RESET" : "WIPE";
}

void DeviceConfirm::setEntryCount(int count)
{
	m_entryCount = count;
	updateTexts();
}

void DeviceConfirm::setRestoreFile(const QString &name, const QDateTime &saved, const QString &sealNote)
{
	m_restoreName = name;
	m_restoreSaved = saved;
	m_restoreSealNote = sealNote;
	updateTexts();
}

void DeviceConfirm::setLastBackup(const QDateTime &when, bool canBackUp)
{
	if (when.isValid()) {
		m_backupLabel->setText("Your last backup was " + DevicePage::agoText(when) + ".");
	} else {
		m_backupLabel->setText("This Signet hasn\u2019t been backed up on this computer yet.");
	}
	m_backupLink->setVisible(canBackUp);
	placeCard();
}

void DeviceConfirm::updateTexts()
{
	QString entries = allEntries(m_entryCount);
	switch (m_kind) {
	case Wipe:
		m_heading->setText("Wipe this Signet?");
		m_desc->setText(QString("Wiping erases %1 on this Signet: accounts, bookmarks and everything else. "
					"It then stays empty until you set it up again or restore a backup.").arg(entries));
		break;
	case Reset:
		m_heading->setText("Reset this Signet?");
		m_desc->setText(QString("Resetting erases %1 on this Signet: accounts, bookmarks and everything else. "
					"You then choose a new master password and start with an empty Signet.").arg(entries));
		break;
	case Restore:
		m_heading->setText("Restore this backup?");
		m_desc->setText(QString("Restoring replaces %1 on this Signet with the ones in %2%3. Anything "
					"added or changed since then is lost.%4")
				.arg(entries).arg(m_restoreName.isEmpty() ? QString("the backup") : m_restoreName)
				.arg(m_restoreSaved.isValid() ? ", saved " + DevicePage::dateText(m_restoreSaved) : QString())
				.arg(m_restoreSealNote.isEmpty() ? QString() : " " + m_restoreSealNote));
		break;
	}
	m_card->setAccessibleName(m_heading->text());
	placeCard();
}

void DeviceConfirm::updateGo()
{
	bool ok = m_tick->isChecked();
	if (m_kind != Restore) {
		ok = ok && m_word->edit()->text().trimmed().toUpper() == word();
	}
	m_go->setEnabled(ok);
}

void DeviceConfirm::go()
{
	if (!m_go->isEnabled() || !m_ask->isVisible()) {
		return;
	}
	emit confirmed();
}

void DeviceConfirm::showLocking()
{
	m_ask->hide();
	m_hold->show();
	m_holdCard->setPhase(ActivityCard::Working);
	m_holdCard->setTitle("Locking your Signet first");
	m_holdCard->setText(m_kind == Restore ? "A backup can only be restored while it\u2019s locked." :
			    (m_kind == Reset ? "It can only be reset while it\u2019s locked." :
			     "It can only be wiped while it\u2019s locked."));
	m_holdCard->setBarVisible(false);
	m_holdCard->setButton(QString(), false);
	m_cancel->setEnabled(false);
	setFocus();
	placeCard();
}

ButtonWaitWidget *DeviceConfirm::beginWait(const QString &action, bool longPress)
{
	endWait();
	// Kept hidden; it goes away with the card.
	m_wait = new ButtonWaitWidget(action, longPress, this);
	m_wait->hide();
	m_ask->hide();
	m_hold->show();
	m_holdCard->setPhase(ActivityCard::Waiting);
	QString verb = m_kind == Restore ? "restore it" : (m_kind == Reset ? "reset it" : "wipe it");
	m_holdCard->setTitle(m_wait->title() + " to " + verb);
	m_holdCard->setText(QString(longPress ? "Keep holding for about 2 seconds. " : "") +
			    "Changed your mind? Don\u2019t touch it, and press Cancel. It stays locked, with "
			    "everything still on it.");
	m_holdCard->setBarVisible(false);
	m_holdCard->setButton(QString(), false);
	m_holdCard->follow(m_wait);
	m_cancel->setEnabled(true);
	m_cancel->setFocus();
	placeCard();
	return m_wait;
}

void DeviceConfirm::endWait()
{
	if (m_wait) {
		m_wait->deleteLater();
		m_wait = nullptr;
	}
}

void DeviceConfirm::cancelWait()
{
	if (m_wait) {
		m_wait->cancel();
	}
}

void DeviceConfirm::placeCard()
{
	int margin = Theme::px(24);
	int w = qMin(Theme::px(540), width() - margin * 2);
	w = qMax(w, Theme::px(320));
	m_card->layout()->activate();
	int h = m_card->hasHeightForWidth() ? m_card->heightForWidth(w) : m_card->sizeHint().height();
	h = qMin(h, height() - margin);
	m_card->setGeometry((width() - w) / 2, qMax(margin / 2, (height() - h) / 2), w, h);
	update();
}

void DeviceConfirm::showEvent(QShowEvent *event)
{
	QWidget::showEvent(event);
	placeCard();
	if (m_ask->isVisible()) {
		m_tick->setFocus();
	}
}

bool DeviceConfirm::eventFilter(QObject *watched, QEvent *event)
{
	if (watched == parentWidget() && event->type() == QEvent::Resize) {
		setGeometry(parentWidget()->rect());
		placeCard();
	} else if (watched == m_card && event->type() == QEvent::LayoutRequest) {
		QTimer::singleShot(0, this, [this]() { placeCard(); });
	}
	return QWidget::eventFilter(watched, event);
}

void DeviceConfirm::paintEvent(QPaintEvent *event)
{
	Q_UNUSED(event);
	QPainter p(this);
	p.fillRect(rect(), QColor(5, 6, 8, 189));
	// A soft shadow under the card.
	p.setRenderHint(QPainter::Antialiasing);
	QRectF r = m_card->geometry();
	qreal radius = Theme::px(20);
	for (int i = 1; i <= 8; i++) {
		qreal grow = i * Theme::scale() * 3;
		p.setPen(Qt::NoPen);
		p.setBrush(QColor(0, 0, 0, 18 - i * 2));
		p.drawRoundedRect(r.adjusted(-grow / 2, grow / 2, grow / 2, grow), radius + grow / 2, radius + grow / 2);
	}
}

void DeviceConfirm::mousePressEvent(QMouseEvent *event)
{
	// Clicks outside the card do nothing (they don't reach the window).
	event->accept();
}

void DeviceConfirm::keyPressEvent(QKeyEvent *event)
{
	switch (event->key()) {
	case Qt::Key_Escape:
		if (m_ask->isVisible()) {
			emit closeRequested();
		} else if (m_wait) {
			cancelWait();
		}
		return;
	case Qt::Key_Return:
	case Qt::Key_Enter: {
		// Enter on a focused button presses it; anywhere else it is the
		// red button, once it works.
		QAbstractButton *b = qobject_cast<QAbstractButton *>(QApplication::focusWidget());
		if (b && b != m_tick && isAncestorOf(b)) {
			b->click();
		} else if (m_ask->isVisible() && m_go->isEnabled()) {
			go();
		}
		return;
	}
	default:
		break;
	}
	QWidget::keyPressEvent(event);
}

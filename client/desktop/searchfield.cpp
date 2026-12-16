#include "searchfield.h"
#include "theme.h"

#include <QEvent>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPainter>

SearchField::SearchField(QWidget *parent) :
	QWidget(parent)
{
	m_hint = Theme::keyText(QKeySequence(Qt::CTRL | Qt::Key_F));
	setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	setFixedHeight(Theme::px(46));
	setCursor(Qt::IBeamCursor);

	m_edit = new QLineEdit();
	m_edit->setFrame(false);
	m_edit->setClearButtonEnabled(false);
	updateAccent();
	connect(Theme::Notifier::get(), SIGNAL(changed()), this, SLOT(updateAccent()));
	m_edit->installEventFilter(this);

	QHBoxLayout *l = new QHBoxLayout(this);
	// Room on the left for the search icon and on the right for "Ctrl F".
	l->setContentsMargins(Theme::px(14) + Theme::px(18) + Theme::px(10), 0,
			      Theme::px(12) + Theme::keyHintWidth(m_hint) + Theme::px(10), 0);
	l->addWidget(m_edit);
}

void SearchField::updateAccent()
{
	const Theme::Palette &c = Theme::colors();
	m_edit->setStyleSheet(QString("QLineEdit { background: transparent; border: none; padding: 0; color: %1;"
				      " font-size: %2px; selection-background-color: %3; selection-color: %4 }")
			      .arg(c.text.name()).arg(Theme::px(15)).arg(Theme::accent().name()).arg(c.onAccent.name()));
	update();
}

void SearchField::setPlaceholder(const QString &text)
{
	m_edit->setPlaceholderText(text);
	m_edit->setAccessibleName(text);
}

QSize SearchField::sizeHint() const
{
	return QSize(Theme::px(400), Theme::px(46));
}

void SearchField::mousePressEvent(QMouseEvent *event)
{
	Q_UNUSED(event);
	m_edit->setFocus();
}

bool SearchField::eventFilter(QObject *watched, QEvent *event)
{
	if (watched == m_edit && (event->type() == QEvent::FocusIn || event->type() == QEvent::FocusOut)) {
		update();
	}
	return QWidget::eventFilter(watched, event);
}

void SearchField::paintEvent(QPaintEvent *event)
{
	Q_UNUSED(event);
	const Theme::Palette &c = Theme::colors();
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	QColor border = m_edit->hasFocus() ? Theme::mix(Theme::accent(), c.field, 0.55) : c.fieldBorder;
	p.setPen(QPen(border, 1));
	p.setBrush(c.field);
	p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), Theme::px(12), Theme::px(12));
	int is = Theme::px(18);
	p.drawPixmap(QPointF(Theme::px(14), (height() - is) / 2.0), Theme::pixmap("search", c.textSoft, 18));
	int hw = Theme::keyHintWidth(m_hint);
	Theme::drawKeyHint(&p, QRectF(width() - Theme::px(12) - hw, 0, hw, height()), m_hint, c.textSoft);
}

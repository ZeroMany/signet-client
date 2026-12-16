#include "buttonwaitdialog.h"
#include "buttonwaitwidget.h"
#include "theme.h"

#include <QPainter>
#include <QVBoxLayout>

ButtonWaitDialog::ButtonWaitDialog(QString title, QString action, QWidget *parent, bool longPress) :
	QDialog(parent, Qt::Dialog | Qt::MSWindowsFixedSizeDialogHint | Qt::WindowTitleHint | Qt::WindowCloseButtonHint)
{
	setWindowTitle(title);
	setWindowModality(Qt::WindowModal);

	m_card = new ButtonWaitWidget(action, longPress, this);
	connect(m_card, SIGNAL(canceled()), this, SLOT(cancelWait()));
	connect(m_card, SIGNAL(timeout()), this, SLOT(cancelWait()));

	QVBoxLayout *layout = new QVBoxLayout(this);
	int margin = Theme::px(14);
	layout->setContentsMargins(margin, margin, margin, margin);
	layout->addWidget(m_card);

	// What a screen reader says when the window opens.
	setAccessibleName(title);
	setAccessibleDescription(m_card->title() + " " + m_card->detail());
	m_card->setAccessibleName(m_card->title());
	m_card->setAccessibleDescription(m_card->detail());
	m_card->setToolTip(m_card->title() + " " + m_card->detail());

	setFixedSize(Theme::px(580), m_card->sizeHint().height() + margin * 2);
}

void ButtonWaitDialog::paintEvent(QPaintEvent *event)
{
	Q_UNUSED(event);
	QPainter p(this);
	p.fillRect(rect(), Theme::colors().window);
}

void ButtonWaitDialog::cancelWait()
{
	done(QMessageBox::Cancel);
}

void ButtonWaitDialog::resetTimeout()
{
	m_card->resetTimeout();
}

void ButtonWaitDialog::signetdevTimerEvent(int val)
{
	m_card->signetdevTimerEvent(val);
}

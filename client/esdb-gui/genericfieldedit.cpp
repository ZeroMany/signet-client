#include "genericfieldedit.h"
#include "buttonwaitdialog.h"
#include "signetapplication.h"

#include "entryform.h"
#include "pagewidgets.h"
#include "theme.h"
#include "themebutton.h"

#include <QWidget>
#include <QPushButton>
#include <QBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QAction>
#include <QClipboard>
#include "safeactions.h"
#include <QApplication>
#include <QMessageBox>

extern "C" {
#include "signetdev/host/signetdev.h"
}

genericFieldEdit::genericFieldEdit(const QString &name, bool secretField, QWidget *parent) :
	m_name(name),
	m_parent(parent),
	m_widget(nullptr),
	m_copyButton(nullptr),
	m_typeButton(nullptr),
	m_deleteButton(nullptr),
	m_editWidget(nullptr),
	m_buttonWait(nullptr),
	m_showAction(nullptr),
	m_secretField(secretField),
	m_shown(true),
	m_enableHideCheckbox(true),
	m_signetdevCmdToken(-1)
{
	SignetApplication *app = SignetApplication::get();
	QObject::connect(app, SIGNAL(signetdevCmdResp(signetdevCmdRespInfo)),
			 this, SLOT(signetdevCmdResp(signetdevCmdRespInfo)));
	QObject::connect(Theme::Notifier::get(), &Theme::Notifier::changed, this, [this]() {
		restyle();
	});
}

bool genericFieldEdit::isSecretField() const
{
	return m_secretField;
}

void genericFieldEdit::restyle()
{
	if (m_showAction) {
		setShown(m_shown);
	}
	if (m_editWidget && !qobject_cast<EntryForm::MenuBox *>(m_editWidget)) {
		EntryForm::styleInput(m_editWidget);
	}
}

void genericFieldEdit::addButtons(QBoxLayout *layout, bool canRemove, bool outputEnable, Qt::Alignment align)
{
	QString name = displayName();
	QLineEdit *line = qobject_cast<QLineEdit *>(m_editWidget);
	if (isSecretField() && m_enableHideCheckbox && line) {
		m_showAction = line->addAction(QIcon(), QLineEdit::TrailingPosition);
		connect(m_showAction, SIGNAL(triggered()), this, SLOT(toggleShown()));
		setShown(false);
	}
	if (outputEnable) {
		m_copyButton = EntryForm::iconButton("copy", "Copy " + name);
		m_typeButton = EntryForm::iconButton("keyboard", "Type " + name + " with the Signet");
		layout->addWidget(m_copyButton, 0, align);
		layout->addWidget(m_typeButton, 0, align);
		connect(m_copyButton, SIGNAL(clicked(bool)), this, SLOT(copyPressed()));
		connect(m_typeButton, SIGNAL(clicked(bool)), this, SLOT(typePressed()));
	}
	if (canRemove) {
		m_deleteButton = EntryForm::iconButton("trash", "Remove " + name);
		layout->addWidget(m_deleteButton, 0, align);
		connect(m_deleteButton, SIGNAL(clicked(bool)), this, SLOT(deletePressed()));
	}
}

void genericFieldEdit::createWidget(bool canRemove, QWidget *editWidget, bool outputEnable)
{
	const Theme::Palette &c = Theme::colors();
	m_editWidget = editWidget;
	if (!qobject_cast<EntryForm::MenuBox *>(m_editWidget)) {
		m_editWidget->setAccessibleName(displayName());
	}
	m_widget = new QWidget();
	if (!outputEnable) {
		// An entry type's field: its name, then its type.
		QHBoxLayout *row = new QHBoxLayout(m_widget);
		row->setContentsMargins(0, 0, 0, 0);
		row->setSpacing(Theme::px(8));
		QLabel *label = PageUi::makeLabel(displayName(), 14, 600, c.text, false);
		label->setTextFormat(Qt::PlainText);
		label->setBuddy(m_editWidget);
		row->addWidget(label, 1);
		m_editWidget->setFixedWidth(Theme::px(160));
		row->addWidget(m_editWidget);
		addButtons(row, canRemove, false, Qt::Alignment());
		restyle();
		return;
	}
	QVBoxLayout *v = new QVBoxLayout(m_widget);
	v->setContentsMargins(0, 0, 0, 0);
	v->setSpacing(Theme::px(7));
	v->addWidget(EntryForm::fieldLabel(displayName(), m_editWidget));
	QHBoxLayout *row = new QHBoxLayout();
	row->setContentsMargins(0, 0, 0, 0);
	row->setSpacing(Theme::px(4));
	m_editWidget->setFixedHeight(Theme::px(44));
	row->addWidget(m_editWidget, 1);
	row->addSpacing(Theme::px(4));
	addButtons(row, canRemove, outputEnable, Qt::Alignment());
	v->addLayout(row);
	restyle();
}

void genericFieldEdit::createTallWidget(int rows, bool canRemove, QWidget *editWidget)
{
	m_editWidget = editWidget;
	m_editWidget->setAccessibleName(displayName());
	m_widget = new QWidget();
	QVBoxLayout *v = new QVBoxLayout(m_widget);
	v->setContentsMargins(0, 0, 0, 0);
	v->setSpacing(Theme::px(7));
	v->addWidget(EntryForm::fieldLabel(displayName(), m_editWidget));
	QHBoxLayout *row = new QHBoxLayout();
	row->setContentsMargins(0, 0, 0, 0);
	row->setSpacing(Theme::px(4));
	// About rows + 1 lines; longer text scrolls.
	m_editWidget->setFixedHeight(Theme::px(21 * (rows + 1) + 22));
	row->addWidget(m_editWidget, 1);
	row->addSpacing(Theme::px(4));
	addButtons(row, canRemove, true, Qt::AlignTop);
	v->addLayout(row);
	restyle();
}

void genericFieldEdit::setShown(bool shown)
{
	m_shown = shown;
	if (shown) {
		showContent();
	} else {
		hideContent();
	}
	if (m_showAction) {
		QString text = (shown ? "Hide " : "Show ") + displayName();
		m_showAction->setIcon(QIcon(Theme::pixmap(shown ? "eyeOff" : "eye", Theme::colors().textSoft, 18)));
		m_showAction->setToolTip(text);
		m_showAction->setText(text);
	}
}

void genericFieldEdit::toggleShown()
{
	setShown(!m_shown);
}

void genericFieldEdit::typePressed()
{
	QString keys = toString();
	m_keysToType.clear();
	for (auto key : keys) {
		m_keysToType.append(key.unicode());
	}
	if (!::signetdev_can_type_w(m_keysToType.data(), m_keysToType.length())) {
		QMessageBox *msg = new QMessageBox(QMessageBox::Warning, "Type", "Signet can\u2019t type this",
				QMessageBox::NoButton, m_editWidget);
		msg->setInformativeText("It has characters that aren\u2019t on this computer\u2019s keyboard layout. "
					"Copy it instead, or set up the keyboard layout in Settings.");
		QPushButton *copyData = msg->addButton("Copy instead", QMessageBox::AcceptRole);
		msg->addButton("Cancel", QMessageBox::RejectRole);
		msg->setWindowModality(Qt::WindowModal);
		msg->exec();
		QAbstractButton *button = msg->clickedButton();
		if (button == copyData) {
			copyPressed();
		}
		msg->deleteLater();
		return;
	}
	m_buttonWait = new ButtonWaitDialog("Type " + m_name, "type " + m_name, m_parent);
	connect(m_buttonWait, SIGNAL(finished(int)), this, SLOT(typeFieldFinished(int)));
	m_buttonWait->show();
	::signetdev_button_wait(nullptr, &m_signetdevCmdToken);
}

void genericFieldEdit::typeFieldFinished(int rc)
{
	if (rc != QMessageBox::Ok) {
		::signetdev_cancel_button_wait();
	}
	m_buttonWait->deleteLater();
	m_buttonWait = nullptr;
}

void genericFieldEdit::signetdevCmdResp(signetdevCmdRespInfo info)
{
	if (info.token != m_signetdevCmdToken) {
		return;
	}
	m_signetdevCmdToken = -1;

	int code = info.resp_code;

	switch (code) {
	case OKAY:
		switch (info.cmd) {
		case SIGNETDEV_CMD_BUTTON_WAIT: {
			QString keys = toString();
			if (QApplication::focusWindow()) {
				QMessageBox *box = SignetApplication::messageBox(QMessageBox::Warning, "Type", "Click where Signet should type",
				"Signet types into the window that has the keyboard focus, and right now that\u2019s this "
				"app. Press OK, click the box you want filled in the other window, then press the "
				"Signet\u2019s button.", m_buttonWait ? (QWidget *)m_buttonWait : (QWidget *)this);
				connect(box, SIGNAL(finished(int)), this, SLOT(retryTypeData()));
				break;
			}
			if (m_buttonWait) {
				m_buttonWait->done(QMessageBox::Ok);
			}
			::signetdev_type_w(NULL, &m_signetdevCmdToken, (u16 *)m_keysToType.data(), m_keysToType.length());
		}
		break;
		case SIGNETDEV_CMD_TYPE:
			break;
		}
		break;
	case BUTTON_PRESS_CANCELED:
	case BUTTON_PRESS_TIMEOUT:
	case SIGNET_ERROR_DISCONNECT:
	case SIGNET_ERROR_QUIT:
		if (m_buttonWait)
			m_buttonWait->done(QMessageBox::Ok);
		break;
	default:
		if (m_buttonWait)
			m_buttonWait->done(QMessageBox::Ok);
		abort();
		return;
	}
}

void genericFieldEdit::retryTypeData()
{
	if (m_buttonWait) {
		m_buttonWait->resetTimeout();
	}
	::signetdev_button_wait(NULL, &m_signetdevCmdToken);
}

void genericFieldEdit::copyPressed()
{
	SafeActions::copySecret(toString());
}

void genericFieldEdit::deletePressed()
{
	emit remove(m_name);
}

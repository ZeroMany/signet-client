#include "cleartextpasswordeditor.h"
#include "buttonwaitdialog.h"
#include "passwordedit.h"
#include "theme.h"

#include <QBoxLayout>
#include <QCloseEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>

cleartextPasswordEditor::cleartextPasswordEditor(int index, struct cleartext_pass *p, QWidget *parent) :
	PanelDialog(QString("Password slot %1").arg(index + 1), "keyboard",
		    "The Signet types this password by itself, without this app.", parent),
	m_index(index),
	m_pass(p),
	m_signetdevCmdToken(-1),
	m_randToken(-1),
	m_buttonWaitDialog(nullptr),
	m_changesMade(false)
{
	SignetApplication *app = SignetApplication::get();
	connect(app, SIGNAL(signetdevCmdResp(signetdevCmdRespInfo)),
		this, SLOT(signetdevCmdResp(signetdevCmdRespInfo)));
	connect(app, SIGNAL(signetdevGetRandBits(signetdevCmdRespInfo,QByteArray)),
		this, SLOT(signetdevGetRandBits(signetdevCmdRespInfo,QByteArray)));
	setWindowModality(Qt::WindowModal);

	bool empty = p->format != 1;
	m_nameEdit = addInput("Name");
	m_nameEdit->setPlaceholderText("Like Work laptop");
	addSpacing(9);
	m_passwordEdit = addInput("Password", true);
	QHBoxLayout *gen = new QHBoxLayout();
	gen->setContentsMargins(0, Theme::px(2), 0, 0);
	m_generateButton = new ThemeButton("Generate", ThemeButton::Soft);
	m_generateButton->setIconName("generate");
	m_generateButton->setMetrics(34, 9, 13, 11);
	m_generateButton->setToolTip("A new 20 character password from the Signet\u2019s random numbers");
	gen->addWidget(m_generateButton);
	gen->addStretch(1);
	body()->addLayout(gen);
	addSpacing(4);
	addText("Only characters on your keyboard layout can be used, up to " +
		QString::number(CLEARTEXT_PASS_PASS_SIZE - 1) + " of them.");
	m_error = addError();

	if (!empty) {
		m_nameEdit->setText(QString::fromUtf8(p->name_utf8));
		m_passwordEdit->setText(QString::fromUtf8(p->password_utf8));
	}

	setPrimary("Save");
	m_saveButton = primaryButton();
	m_saveButton->setEnabled(false);
	setFooterNote("You\u2019ll press the Signet\u2019s button once to confirm.");
	finish(520, 470, 400);

	connect(m_nameEdit, SIGNAL(textEdited(QString)), this, SLOT(edited()));
	connect(m_passwordEdit, SIGNAL(textEdited(QString)), this, SLOT(edited()));
	connect(m_generateButton, SIGNAL(clicked()), this, SLOT(generate()));
	connect(m_saveButton, SIGNAL(clicked()), this, SLOT(savePressed()));
	m_nameEdit->setFocus();
}

void cleartextPasswordEditor::edited()
{
	m_changesMade = true;
	setError(m_error, QString());
	m_saveButton->setEnabled(!m_nameEdit->text().trimmed().isEmpty() && !m_passwordEdit->text().isEmpty());
}

void cleartextPasswordEditor::generate()
{
	if (m_randToken != -1) {
		return;
	}
	m_generateButton->setEnabled(false);
	m_generateButton->setText("Generating\u2026");
	::signetdev_get_rand_bits(nullptr, &m_randToken, 20);
}

void cleartextPasswordEditor::signetdevGetRandBits(signetdevCmdRespInfo info, QByteArray block)
{
	if (info.token != m_randToken) {
		return;
	}
	m_randToken = -1;
	m_generateButton->setEnabled(true);
	m_generateButton->setText("Generate");
	if (info.resp_code != OKAY) {
		return;
	}
	m_passwordEdit->setText(PasswordEdit::makePassword(block, 20, "!@#$%^&*()"));
	m_passwordEdit->setEchoMode(QLineEdit::Normal);
	edited();
}

void cleartextPasswordEditor::savePressed()
{
	QString name = m_nameEdit->text().trimmed();
	QString password = m_passwordEdit->text();
	QByteArray nameUTF8 = name.toUtf8();
	QByteArray passwordUTF8 = password.toUtf8();

	m_passNext = *m_pass;

	m_passNext.format = 1;
	m_passNext.scancode_entries = 0;

	if (nameUTF8.size() > (CLEARTEXT_PASS_NAME_SIZE - 1)) {
		setError(m_error, "The name is too long. It can be up to " +
			 QString::number(CLEARTEXT_PASS_NAME_SIZE - 1) + " bytes.");
		return;
	}

	if (passwordUTF8.size() > (CLEARTEXT_PASS_PASS_SIZE - 1)) {
		setError(m_error, "The password is too long. It can be up to " +
			 QString::number(CLEARTEXT_PASS_PASS_SIZE - 1) + " characters.");
		return;
	}

	strncpy(m_passNext.name_utf8, nameUTF8.data(), CLEARTEXT_PASS_NAME_SIZE - 1);
	strncpy(m_passNext.password_utf8, passwordUTF8.data(), CLEARTEXT_PASS_PASS_SIZE - 1);

	int out_len = CLEARTEXT_PASS_SCANCODE_ENTRIES;

	int rc = signetdev_to_scancodes_w((const u16 *)password.data(), password.length(), (u16 *)m_passNext.scancodes, &out_len);

	switch (rc) {
	case 1:
		setError(m_error, "The password is too long for the Signet to type.");
		return;
	case 2:
		setError(m_error, "The password has characters that aren\u2019t on your keyboard layout, so the Signet can\u2019t type it.");
		return;
	}

	m_passNext.scancode_entries = out_len;
	m_buttonWaitDialog = new ButtonWaitDialog("Save password slot", "save the password slot", this, false);
	m_saveButton->setEnabled(false);
	connect(m_buttonWaitDialog, SIGNAL(finished(int)), this, SLOT(buttonWaitFinished(int)));
	m_buttonWaitDialog->show();
	::signetdev_write_cleartext_password(nullptr, &m_signetdevCmdToken, m_index, &m_passNext);
}

void cleartextPasswordEditor::signetdevCmdResp(signetdevCmdRespInfo info)
{
	if (info.token != m_signetdevCmdToken) {
		return;
	}
	if (m_buttonWaitDialog) {
		m_buttonWaitDialog->done(QMessageBox::Ok);
	}
	if (info.resp_code == OKAY) {
		*m_pass = m_passNext;
		m_changesMade = false;
		accept();
	} else {
		m_saveButton->setEnabled(true);
		if (info.resp_code != BUTTON_PRESS_CANCELED && info.resp_code != BUTTON_PRESS_TIMEOUT) {
			setError(m_error, "The Signet couldn\u2019t save the slot. Try again.");
		}
	}
}

void cleartextPasswordEditor::buttonWaitFinished(int result)
{
	if (result != QMessageBox::Ok) {
		::signetdev_cancel_button_wait();
	}
	if (m_buttonWaitDialog)
		m_buttonWaitDialog->deleteLater();
	m_buttonWaitDialog = nullptr;
}

void cleartextPasswordEditor::closeEvent(QCloseEvent *event)
{
	if (m_changesMade) {
		QMessageBox *box = new QMessageBox(QMessageBox::Question, windowTitle(),
                           "Save the changes to this slot?",
                           QMessageBox::Yes |
                           QMessageBox::No,
                           this);
		box->setInformativeText("If you don\u2019t, the slot stays as it was.");
		box->button(QMessageBox::Yes)->setText("Save");
		box->button(QMessageBox::No)->setText("Don\u2019t save");
		box->setDefaultButton(QMessageBox::Yes);
		connect(box, SIGNAL(finished(int)), this, SLOT(saveOnCloseDialogFinished(int)));
		box->setWindowModality(Qt::WindowModal);
		box->setAttribute(Qt::WA_DeleteOnClose);
		box->show();
		event->ignore();
		return;
	}
	event->accept();
}

void cleartextPasswordEditor::saveOnCloseDialogFinished(int rc)
{
	if (rc == QMessageBox::Yes) {
		savePressed();
	} else {
		m_changesMade = false;
		done(0);
	}
}

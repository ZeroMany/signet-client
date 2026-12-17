#include "cleartextpasswordselector.h"
#include "cleartextpasswordeditor.h"
#include "signetapplication.h"
#include "buttonwaitdialog.h"
#include "entryform.h"
#include "pagewidgets.h"
#include "theme.h"

#include <QBoxLayout>
#include <QLabel>
#include <QMessageBox>

extern "C" {
#include "signetdev/host/signetdev.h"
}

using namespace PageUi;

cleartextPasswordSelector::cleartextPasswordSelector(QVector<int> formats, QStringList names, QWidget *parent) :
	PanelDialog("Password slots", "keyboard",
		    "Passwords the Signet keeps in its own slots and types by itself, without this app.", parent),
	m_formats(formats),
	m_names(names),
	m_signetdevCmdToken(-1),
	m_index(-1),
	m_buttonWaitDialog(NULL)
{
	SignetApplication *app = SignetApplication::get();
	connect(app, SIGNAL(signetdevReadCleartextPassword(signetdevCmdRespInfo,cleartext_pass)),
		this, SLOT(signetdevReadCleartextPassword(signetdevCmdRespInfo,cleartext_pass)));
	connect(app, SIGNAL(signetdevCmdResp(signetdevCmdRespInfo)),
		this, SLOT(signetdevCmdResp(signetdevCmdRespInfo)));
	setWindowModality(Qt::WindowModal);

	const Theme::Palette &c = Theme::colors();
	body()->setSpacing(0);
	if (formats.size() == names.size()) {
		for (int i = 0; i < formats.size(); i++) {
			SettingRow *row = new SettingRow(i > 0, true);
			QHBoxLayout *rl = new QHBoxLayout(row);
			rl->setContentsMargins(0, Theme::px(12), 0, Theme::px(12));
			rl->setSpacing(Theme::px(12));
			QVBoxLayout *words = new QVBoxLayout();
			words->setSpacing(Theme::px(2));
			words->addWidget(makeLabel(QString("Slot %1").arg(i + 1), 12, 600, c.textSoft, false));
			SlotRow r;
			r.name = makeLabel(QString(), 15, 600, c.text, false);
			r.name->setTextFormat(Qt::PlainText);
			words->addWidget(r.name);
			rl->addLayout(words, 1);
			r.open = rowButton(QString());
			rl->addWidget(r.open);
			r.clear = EntryForm::iconButton("trash", QString("Clear slot %1").arg(i + 1));
			rl->addWidget(r.clear);
			body()->addWidget(row);
			connect(r.open, &QAbstractButton::clicked, this, [this, i]() { openPressed(i); });
			connect(r.clear, &QAbstractButton::clicked, this, [this, i]() { deletePressed(i); });
			m_rows.append(r);
			updateRow(i);
		}
	}
	cancelButton()->setText("Close");
	setFooterNote("Changing or clearing a slot asks you to press the Signet\u2019s button.");
	finish(560, 480, 400);
}

void cleartextPasswordSelector::updateRow(int index)
{
	const Theme::Palette &c = Theme::colors();
	SlotRow &r = m_rows[index];
	bool used = m_formats.at(index) == 1;
	r.name->setText(used ? m_names.at(index) : QString("Empty"));
	Theme::styleLabel(r.name, 15, used ? 600 : 400, used ? c.text : c.textSoft);
	r.open->setText(used ? "Edit\u2026" : "Set up\u2026");
	r.open->setAccessibleName(QString(used ? "Edit slot %1" : "Set up slot %1").arg(index + 1));
	r.clear->setVisible(used);
}

void cleartextPasswordSelector::setBusy(bool busy)
{
	for (SlotRow &r : m_rows) {
		r.open->setEnabled(!busy);
		r.clear->setEnabled(!busy);
	}
}

void cleartextPasswordSelector::deletePressed(int index)
{
	m_index = index;
	m_buttonWaitDialog = new ButtonWaitDialog("Clear password slot", "clear the password slot", this, false);
	connect(m_buttonWaitDialog, SIGNAL(finished(int)), this, SLOT(buttonWaitFinished(int)));
	m_buttonWaitDialog->show();
	setBusy(true);
	struct cleartext_pass p;
	memset(&p, 0, sizeof(p));
	p.format = 0xff;
	::signetdev_write_cleartext_password(NULL, &m_signetdevCmdToken, m_index, &p);
}

void cleartextPasswordSelector::buttonWaitFinished(int result)
{
	m_buttonWaitDialog->deleteLater();
	if (result != QMessageBox::Ok) {
		::signetdev_cancel_button_wait();
		setBusy(false);
	}
	m_buttonWaitDialog = NULL;
}

void cleartextPasswordSelector::signetdevCmdResp(signetdevCmdRespInfo info)
{
	if (info.token != m_signetdevCmdToken) {
		return;
	}
	m_signetdevCmdToken = -1;
	if (m_buttonWaitDialog) {
		m_buttonWaitDialog->done(QMessageBox::Ok);
	}
	setBusy(false);
	if (info.resp_code == OKAY) {
		m_formats.replace(m_index, 0xff);
		updateRow(m_index);
	} else if (info.resp_code != BUTTON_PRESS_CANCELED && info.resp_code != BUTTON_PRESS_TIMEOUT) {
		SignetApplication::messageBoxError(QMessageBox::Critical,
                           "Clear password slot",
                           "The Signet couldn\u2019t clear the slot. Try again.",
                           this);
	}
}

void cleartextPasswordSelector::signetdevReadCleartextPassword(signetdevCmdRespInfo info, cleartext_pass pass)
{
	if (info.token != m_signetdevCmdToken) {
		return;
	}
	m_signetdevCmdToken = -1;
	if (m_buttonWaitDialog)
		m_buttonWaitDialog->done(QMessageBox::Ok);
	setBusy(false);
	if (info.resp_code == OKAY) {
		cleartextPasswordEditor *e = new cleartextPasswordEditor(m_index, &pass, this);
		e->exec();
		e->deleteLater();
		m_formats.replace(m_index, pass.format);
		m_names.replace(m_index, QString::fromUtf8(pass.name_utf8));
		updateRow(m_index);
	} else if (info.resp_code != BUTTON_PRESS_CANCELED && info.resp_code != BUTTON_PRESS_TIMEOUT) {
		SignetApplication::messageBoxError(QMessageBox::Critical,
                   QString("Open password slot"),
                   QString("The Signet couldn\u2019t read slot %1. Try again.").arg(m_index + 1),
                   this);
	}
}

void cleartextPasswordSelector::openPressed(int index)
{
	m_index = index;
	m_buttonWaitDialog = new ButtonWaitDialog("Open password slot", "open the password slot", this, false);
	connect(m_buttonWaitDialog, SIGNAL(finished(int)), this, SLOT(buttonWaitFinished(int)));
	m_buttonWaitDialog->show();
	setBusy(true);
	::signetdev_read_cleartext_password(NULL, &m_signetdevCmdToken, m_index);
}

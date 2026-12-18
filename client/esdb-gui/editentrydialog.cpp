#include "editentrydialog.h"
#include "buttonwaitdialog.h"
#include "esdb.h"

#include "signetapplication.h"

extern "C" {
#include "signetdev/host/signetdev.h"
}

#include <QBoxLayout>
#include <QPushButton>
#include <QLabel>
#include <QCloseEvent>
#include <QStringList>

#include "style.h"

// "Account" or "Credit Card" in the middle of a sentence: "account",
// "credit card". Words in capitals, like "SSH", stay as they are.
static QString sentenceCase(const QString &name)
{
	QStringList words = name.split(' ');
	for (QString &w : words) {
		if (w.size() > 1 && w.at(0).isUpper() && w.mid(1) == w.mid(1).toLower()) {
			w[0] = w.at(0).toLower();
		} else if (w.size() == 1) {
			w = w.toLower();
		}
	}
	return words.join(' ');
}

EditEntryDialog::EditEntryDialog(QString typeName, int id, QWidget *parent) :
	QDialog(parent),
    m_typeName(typeName),
	m_signetdevCmdToken(-1),
	m_isOversized(false),
	m_dataOversized(nullptr),
	m_buttonWaitDialog(nullptr),
	m_undoChangesButton(nullptr),
	m_changesMade(false),
	m_closeOnSave(false),
	m_id(id),
	m_settingFields(false),
    m_entry(nullptr)
{
	m_isNew = true;
	setWindowModality(Qt::WindowModal);
	setWindowTitle("New " + sentenceCase(typeName));
}


EditEntryDialog::EditEntryDialog(QString typeName, esdbEntry *ent, QWidget *parent) :
	QDialog(parent),
	m_typeName(typeName),
	m_signetdevCmdToken(-1),
	m_isOversized(false),
	m_dataOversized(nullptr),
	m_buttonWaitDialog(nullptr),
	m_undoChangesButton(nullptr),
	m_submitButton(nullptr),
	m_changesMade(false),
	m_closeOnSave(false),
	m_id(ent->id),
	m_settingFields(false),
	m_entry(ent)
{
	setWindowModality(Qt::WindowModal);
	setWindowTitle("Edit " + sentenceCase(typeName));
	m_isNew = false;
}

void EditEntryDialog::connectDevice()
{
	setWindowModality(Qt::WindowModal);
	SignetApplication *app = SignetApplication::get();
	connect(app, SIGNAL(signetdevCmdResp(signetdevCmdRespInfo)),
		this, SLOT(signetdevCmdResp(signetdevCmdRespInfo)));
}

void EditEntryDialog::setupCustom(QAbstractButton *submit, QLabel *oversized)
{
	connectDevice();
	m_submitButton = submit;
	m_undoChangesButton = nullptr;
	m_dataOversized = oversized;
	m_dataOversized->hide();
	m_closeOnSave = true;
	connect(m_submitButton, SIGNAL(clicked()), this, SLOT(submitButtonPressed()));
	m_submitButton->setDisabled(true);
}

void EditEntryDialog::setupBase()
{
	connectDevice();

	QPushButton *submit = new QPushButton(m_isNew ? "&Create" : "&Save");
	m_submitButton = submit;
	connect(m_submitButton, SIGNAL(pressed()), this, SLOT(submitButtonPressed()));
	submit->setDefault(true);
	m_submitButton->setDisabled(true);

	if (!m_isNew) {
		m_undoChangesButton = new QPushButton("Undo");
		m_undoChangesButton->setDisabled(true);
		connect(m_undoChangesButton, SIGNAL(pressed()), SLOT(undoButtonPressed()));
	}

	QPushButton *closeButton = new QPushButton("Close");
	connect(closeButton, SIGNAL(pressed()), this, SLOT(accept()));

	m_buttons = new QBoxLayout(QBoxLayout::LeftToRight);
	m_buttons->addWidget(m_submitButton);
	if (!m_isNew) {
		m_buttons->addWidget(m_undoChangesButton);
	}
	m_buttons->addWidget(closeButton);

	m_dataOversized = new errorText("This entry is too large to save. Make it shorter first.");
	m_dataOversized->hide();
}

void EditEntryDialog::setup(QLayout *layout)
{
	setupBase();
	QBoxLayout *mainLayout = new QBoxLayout(QBoxLayout::TopToBottom);
	mainLayout->setAlignment(Qt::AlignTop);
	mainLayout->addLayout(layout);
	mainLayout->addWidget(m_dataOversized);
	mainLayout->addLayout(m_buttons);
	setLayout(mainLayout);
}

void EditEntryDialog::setup(QWidget *widget)
{
	setupBase();
	QBoxLayout *mainLayout = new QBoxLayout(QBoxLayout::TopToBottom);
	mainLayout->setAlignment(Qt::AlignTop);
	mainLayout->addWidget(widget);
	mainLayout->addWidget(m_dataOversized);
	mainLayout->addLayout(m_buttons);
	setLayout(mainLayout);
}

void EditEntryDialog::oversizedDialog()
{
	m_isOversized = true;
	m_submitButton->setDisabled(true);
	m_dataOversized->show();
	SignetApplication::messageBox(QMessageBox::Warning, "Entry too large", "This entry is too large to save",
		"Make it shorter, for example by removing notes or extra fields, then save again.", this);
}

void EditEntryDialog::submitButtonPressed()
{
	QString title = (m_isNew ? "Add " : "Save ") + sentenceCase(m_typeName);
	QString name = QString::fromUtf8("\u201C") + entryName() + QString::fromUtf8("\u201D");
	QString action = m_isNew ? "save " + name : "save the changes to " + name;

	block blk;
	auto tmp = createEntry(m_id);
	applyChanges(tmp);
	tmp->toBlock(&blk);

	if (m_isNew) {
		m_entry = tmp;
	} else {
		delete tmp;
	}

	if (blk.data.size() > ::signetdev_max_entry_data_size()) {
		if (m_isNew) {
			delete m_entry;
			m_entry = nullptr;
		}
		oversizedDialog();
		return;
	}

	m_buttonWaitDialog = new ButtonWaitDialog(title, action, this);
	connect(m_buttonWaitDialog, SIGNAL(finished(int)), this, SLOT(submitEntryFinished(int)));
	m_buttonWaitDialog->show();

	::signetdev_update_uid(nullptr, &m_signetdevCmdToken,
                   m_id,
                   blk.data.size(),
                   (const u8 *)blk.data.data(),
			       (const u8 *)blk.mask.data());
}

void EditEntryDialog::undoButtonPressed()
{
	m_settingFields = true;
	undoChanges();
	m_settingFields = false;
	entryNameEdited();
	m_changesMade = false;
	if (m_undoChangesButton) {
		m_undoChangesButton->setDisabled(true);
	}
	m_submitButton->setDisabled(true);
}

void EditEntryDialog::submitEntryFinished(int code)
{
	if (code != QMessageBox::Ok) {
		::signetdev_cancel_button_wait();
	}
	m_buttonWaitDialog->deleteLater();
	m_buttonWaitDialog = nullptr;
}


void EditEntryDialog::signetdevCmdResp(signetdevCmdRespInfo info)
{
	int code = info.resp_code;

	if (m_signetdevCmdToken != info.token) {
		return;
	}
	m_signetdevCmdToken = -1;
	if (m_buttonWaitDialog) {
		m_buttonWaitDialog->done(QMessageBox::Ok);
	}

	switch (code) {
	case OKAY: {
		switch (info.cmd) {
		case SIGNETDEV_CMD_UPDATE_UID:
			if (m_isNew) {
				emit entryCreated(m_entry);
				accept();
			} else {
				applyChanges(m_entry);
				emit entryChanged(m_id);
				m_submitButton->setDisabled(true);
				if (m_undoChangesButton) {
					m_undoChangesButton->setDisabled(true);
				}
				m_changesMade = false;
				if (m_closeOnSave) {
					accept();
				}
			}
			break;
		}
	}
	break;
	case NOT_ENOUGH_SPACE:
		oversizedDialog();
		break;
	case BUTTON_PRESS_TIMEOUT:
	case BUTTON_PRESS_CANCELED:
		m_submitButton->setDisabled(false);
		if (m_undoChangesButton) {
			m_undoChangesButton->setDisabled(false);
		}
		break;
	case SIGNET_ERROR_DISCONNECT:
	case SIGNET_ERROR_QUIT:
		reject();
		break;
	default: {
		emit abort();
	}
	break;
	}
}

void EditEntryDialog::edited()
{
	if (!m_settingFields) {
		m_submitButton->setDisabled(false);
		if (m_undoChangesButton) {
			m_undoChangesButton->setDisabled(false);
		}
		m_changesMade = true;

		block blk;
		auto tmp = createEntry(m_id);
		applyChanges(tmp);
		tmp->toBlock(&blk);
		delete tmp;
		if (blk.data.size() > ::signetdev_max_entry_data_size()) {
			m_isOversized = true;
			m_submitButton->setDisabled(true);
			m_dataOversized->show();
		} else {
			m_isOversized = false;
			m_submitButton->setDisabled(false);
			m_dataOversized->hide();
		}
	}
}

void EditEntryDialog::entryNameEdited()
{
	if (!m_isNew) {
		setWindowTitle("Edit " + sentenceCase(m_typeName));
	}
}

void EditEntryDialog::closeEvent(QCloseEvent *event)
{
	if (m_changesMade && !m_isNew) {
		QMessageBox *saveOnClose = new QMessageBox(QMessageBox::Question, windowTitle(),
                "Save your changes?",
                QMessageBox::Yes |
                QMessageBox::No,
                this);
		saveOnClose->setInformativeText("If you don\u2019t, the changes to this entry are lost.");
		saveOnClose->button(QMessageBox::Yes)->setText("Save");
		saveOnClose->button(QMessageBox::No)->setText("Don\u2019t save");
		saveOnClose->setDefaultButton(QMessageBox::Yes);
		connect(saveOnClose, SIGNAL(finished(int)), this, SLOT(saveOnCloseDialogFinished(int)));
		saveOnClose->setWindowModality(Qt::WindowModal);
		saveOnClose->setAttribute(Qt::WA_DeleteOnClose);
		saveOnClose->show();
		event->ignore();
		return;
	}
	event->accept();
}

void EditEntryDialog::saveOnCloseDialogFinished(int rc)
{
	if (rc == QMessageBox::Yes) {
		submitButtonPressed();
	} else {
		m_changesMade = false;
		done(0);
	}
}

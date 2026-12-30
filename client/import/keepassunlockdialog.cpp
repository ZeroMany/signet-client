#include "keepassunlockdialog.h"
#include "signetapplication.h"

#include "core/Database.h"

#include <QBoxLayout>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QLabel>
#include <QLineEdit>

#include <format/KeePass2Reader.h>
#include <keys/PasswordKey.h>
#include <keys/FileKey.h>
#include <core/Database.h>
#include <core/Group.h>
#include <core/Entry.h>

#include "entryform.h"
#include "theme.h"

KeePassUnlockDialog::KeePassUnlockDialog(QFile *file, QWidget *parent) :
	PanelDialog("Open the KeePass file", "folder",
		    QString("To import %1, unlock it the way you do in KeePass: with its password, its "
			    "key file, or both.").arg(QFileInfo(file->fileName()).fileName()), parent),
	m_keePassDatabase(NULL),
	m_databaseFile(file)
{
	m_passwordEdit = addInput("Password", true);
	addSpacing(9);
	QLabel *keyLabel = addLabel("Key file (if it uses one)");
	QHBoxLayout *keyRow = new QHBoxLayout();
	keyRow->setSpacing(Theme::px(8));
	m_keyPathEdit = EntryForm::makeInput("Key file");
	m_keyPathEdit->setPlaceholderText("None");
	keyLabel->setBuddy(m_keyPathEdit);
	keyRow->addWidget(m_keyPathEdit, 1);
	m_keyPathBrowse = new ThemeButton("Choose\u2026", ThemeButton::Outline);
	m_keyPathBrowse->setMetrics(44, 11, 13, 14);
	keyRow->addWidget(m_keyPathBrowse);
	body()->addLayout(keyRow);
	m_warnLabel = addError();

	setPrimary("Open");
	finish(540, 400, 360);
	EntryForm::styleInput(m_keyPathEdit);
	connect(Theme::Notifier::get(), &Theme::Notifier::changed, this, [this]() {
		EntryForm::styleInput(m_keyPathEdit);
	});

	connect(m_passwordEdit, SIGNAL(textEdited(QString)),
		this, SLOT(passwordTextEdited()));
	connect(m_keyPathEdit, SIGNAL(textEdited(QString)),
		this, SLOT(keyFileTextEdited()));
	connect(m_keyPathEdit, SIGNAL(returnPressed()), this, SLOT(okayPressed()));
	connect(primaryButton(), SIGNAL(clicked()),
		this, SLOT(okayPressed()));
	connect(m_keyPathBrowse, SIGNAL(clicked()),
		this, SLOT(keyPathBrowse()));
	m_passwordEdit->setFocus();
}

void KeePassUnlockDialog::okayPressed()
{
	KeePass2Reader *r = new KeePass2Reader();
	CompositeKey k;
	QString password = m_passwordEdit->text();
	QString keyPath = m_keyPathEdit->text().trimmed();
	// A password, unless only a key file was given.
	if (!password.isEmpty() || keyPath.isEmpty()) {
		k.addKey(PasswordKey(password));
	}
	if (!keyPath.isEmpty()) {
		FileKey f;
		if (f.load(keyPath)) {
			k.addKey(f);
		} else {
			setError(m_warnLabel, "That key file couldn\u2019t be read. Choose it again.");
			delete r;
			return;
		}
	}
	m_databaseFile->reset();
	m_keePassDatabase = r->readDatabase(m_databaseFile, k);
	bool newerFormat = !m_keePassDatabase && r->errorString().contains("Unsupported KeePass database version");
	delete r;
	if (newerFormat) {
		setError(m_warnLabel, "This file is in the newer KeePass 4 format, which this app can\u2019t read. "
			 "Export it from KeePass as a CSV file and import that instead.");
	} else if (!m_keePassDatabase) {
		setError(m_warnLabel, "That didn\u2019t open it. Check the password and key file, and try again.");
		m_passwordEdit->setFocus();
		m_passwordEdit->selectAll();
	} else {
		done(0);
	}
}

void KeePassUnlockDialog::cancelPressed()
{
	done(1);
}

void KeePassUnlockDialog::keyPathBrowse()
{
	QString path = QFileDialog::getOpenFileName(this, "Choose the key file");
	if (!path.isEmpty()) {
		m_keyPathEdit->setText(path);
		keyFileTextEdited();
	}
}

void KeePassUnlockDialog::passwordTextEdited()
{
	setError(m_warnLabel, QString());
}

void KeePassUnlockDialog::keyFileTextEdited()
{
	setError(m_warnLabel, QString());
}

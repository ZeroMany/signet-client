#include "entryrenamedialog.h"

#include <QLabel>
#include <QLineEdit>
#include <QString>

EntryRenameDialog::EntryRenameDialog(QString initialName, QWidget *parent) :
	PanelDialog("Import under another name", "edit",
		    QString("Give the imported \u201c%1\u201d a name of its own, so both are kept.").arg(initialName),
		    parent),
	m_okayPressed(false)
{
	setWindowModality(Qt::WindowModal);
	m_newNameEdit = addInput("New name");
	m_warningLabel = addError();
	setPrimary("Import");
	finish(500, 320, 300);

	connect(primaryButton(), SIGNAL(clicked()), this, SLOT(okayPressed()));
	connect(m_newNameEdit, SIGNAL(textEdited(QString)), this, SLOT(textEdited(QString)));
	m_newNameEdit->setText(initialName);
	m_newNameEdit->selectAll();
	m_newNameEdit->setFocus();
}

QString EntryRenameDialog::newName()
{
	return m_newNameEdit->text().trimmed();
}

void EntryRenameDialog::okayPressed()
{
	if (newName().isEmpty()) {
		setError(m_warningLabel, "Type a name for the entry.");
		return;
	} else {
		m_okayPressed = true;
		accept();
	}
}

void EntryRenameDialog::cancelPressed()
{
	reject();
}

void EntryRenameDialog::textEdited(QString s)
{
	if (s.size())
		setError(m_warningLabel, QString());
}

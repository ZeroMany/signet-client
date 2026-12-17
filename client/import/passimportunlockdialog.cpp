#include "passimportunlockdialog.h"

#ifdef Q_OS_UNIX
#include "passimporter.h"

#include <QLabel>
#include <QLineEdit>

PassImportUnlockDialog::PassImportUnlockDialog(PassImporter *importer, QWidget *parent) :
	PanelDialog("Unlock your pass store", "lock",
		    "Your pass entries are encrypted with GPG. Type its passphrase to read them.", parent),
	m_importer(importer)
{
	m_passphraseEdit = addInput("Passphrase", true);
	m_warnLabel = addError();
	setPrimary("Import");
	finish(500, 320, 300);

	connect(primaryButton(), SIGNAL(clicked()),
		this, SLOT(okayPressed()));
	connect(m_passphraseEdit, SIGNAL(textEdited(QString)),
		this, SLOT(passphraseTextEdited()));
	m_passphraseEdit->setFocus();
}

QString PassImportUnlockDialog::passphrase()
{
	return m_passphraseEdit->text();
}

void PassImportUnlockDialog::okayPressed()
{
	if (m_importer->passphraseCheck(m_passphraseEdit->text())) {
		done(0);
	} else {
		setError(m_warnLabel, "That passphrase didn\u2019t work. Check it and try again.");
		m_passphraseEdit->selectAll();
		m_passphraseEdit->setFocus();
	}
}

void PassImportUnlockDialog::cancelPressed()
{
	done(1);
}

// Cancel, Escape and the window's close button all cancel.
void PassImportUnlockDialog::reject()
{
	done(1);
}

void PassImportUnlockDialog::passphraseTextEdited()
{
	setError(m_warnLabel, QString());
}
#endif

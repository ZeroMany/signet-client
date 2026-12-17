#ifndef PASSIMPORTUNLOCKDIALOG_H
#define PASSIMPORTUNLOCKDIALOG_H

#include "paneldialog.h"

class PassImporter;
class QLabel;
class QLineEdit;

//
// Asks for the GPG passphrase of the pass store. exec() gives 0 when it
// was unlocked and 1 when it was cancelled.
//
class PassImportUnlockDialog : public PanelDialog
{
	Q_OBJECT
	PassImporter *m_importer;
	QLabel *m_warnLabel;
	QLineEdit *m_passphraseEdit;
public:
	PassImportUnlockDialog(PassImporter *importer, QWidget *parent);
	QString passphrase();
public slots:
	void okayPressed();
	void cancelPressed();
	void reject() override;
	void passphraseTextEdited();
};

#endif // PASSIMPORTUNLOCKDIALOG_H

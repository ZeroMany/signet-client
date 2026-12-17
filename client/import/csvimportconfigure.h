#ifndef CSVIMPORTCONFIGURE_H
#define CSVIMPORTCONFIGURE_H

#include "paneldialog.h"

template <typename T> class QSet;
class CSVImporter;
struct esdbTypeModule;
class QLabel;
class QLineEdit;

//
// Asks where the rows of one CSV file go: an entry type that's already
// there, or a new one with the name typed. exec() gives Accepted, Rejected
// (stop importing) or m_skippedResponseCode (leave this file out).
//
class CSVImportConfigure : public PanelDialog
{
	Q_OBJECT
	CSVImporter *m_importer;
	EntryForm::ChoiceBox *m_dataTypeChoice;
	QWidget *m_newTypeSection;
	QLineEdit *m_dataTypeEdit;
	esdbTypeModule *m_typeModule;
	QLabel *m_errorLabel;
	QString m_basename;
	const QSet<QString> &m_usedTypeNames;
	bool isNewType() const;
private slots:
	void typeChosen();
	void dataTypeTextEdited();
public:
	QString selectedType(bool &isNew);
	static const int m_skippedResponseCode = QDialog::Accepted + 1;
	CSVImportConfigure(CSVImporter *importer, const QSet<QString> &usedTypeNames, QString basename, QString filename, QWidget *parent = nullptr);
	esdbTypeModule *typeModule()
	{
		return m_typeModule;
	}
private slots:
	void okPressed();
	void skipPressed();
	void cancelPressed();
};

#endif // CSVIMPORTCONFIGURE_H

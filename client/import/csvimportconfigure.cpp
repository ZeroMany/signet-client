#include "csvimportconfigure.h"

#include <QFileInfo>
#include <QLabel>
#include <QLineEdit>
#include <QSet>
#include <QVBoxLayout>

#include "csvimporter.h"
#include "esdbtypemodule.h"
#include "entryform.h"

CSVImportConfigure::CSVImportConfigure(CSVImporter *importer,
		const QSet<QString> &usedTypeNames,
		QString basename,
		QString filename,
		QWidget *parent) :
	PanelDialog("Import a CSV file", "folder",
		    QString("Choose where the rows of %1 go. Each column becomes a field.")
		    .arg(QFileInfo(filename).fileName()), parent),
	m_importer(importer),
	m_dataTypeChoice(nullptr),
	m_typeModule(nullptr),
	m_basename(basename),
	m_usedTypeNames(usedTypeNames)
{
	QLabel *label = addLabel("Import into");
	m_dataTypeChoice = new EntryForm::ChoiceBox("Import into");
	label->setBuddy(m_dataTypeChoice);
	m_dataTypeChoice->addChoice("A new entry type", QString());
	QString chosen;
	auto typeModules = m_importer->typeModules();
	for (auto typeModule : typeModules) {
		m_dataTypeChoice->addChoice(typeModule->name(), typeModule->name());
		if (chosen.isEmpty() && !typeModule->name().compare(basename, Qt::CaseInsensitive)) {
			chosen = typeModule->name();
		}
	}
	m_dataTypeChoice->setCurrentData(chosen);
	body()->addWidget(m_dataTypeChoice);

	m_newTypeSection = beginSection(QString());
	m_dataTypeEdit = addInput("Name of the new entry type");
	m_dataTypeEdit->setText(basename);
	m_errorLabel = addError();
	endSection();
	m_newTypeSection->setVisible(isNewType());

	ThemeButton *skip = addFooterButton("Skip this file");
	setPrimary("Import");
	finish(540, 420, 360);

	connect(primaryButton(), SIGNAL(clicked()), this, SLOT(okPressed()));
	connect(skip, SIGNAL(clicked()), this, SLOT(skipPressed()));
	connect(m_dataTypeChoice, SIGNAL(choiceChanged()), this, SLOT(typeChosen()));
	connect(m_dataTypeEdit, SIGNAL(textEdited(QString)), this, SLOT(dataTypeTextEdited()));
	if (isNewType()) {
		m_dataTypeEdit->setFocus();
		m_dataTypeEdit->selectAll();
	} else {
		m_dataTypeChoice->setFocus();
	}
}

bool CSVImportConfigure::isNewType() const
{
	return m_dataTypeChoice->currentData().isEmpty();
}

void CSVImportConfigure::dataTypeTextEdited()
{
	setError(m_errorLabel, QString());
}

void CSVImportConfigure::typeChosen()
{
	m_newTypeSection->setVisible(isNewType());
	if (isNewType()) {
		m_dataTypeEdit->setText(m_basename);
		m_dataTypeEdit->setFocus();
		m_dataTypeEdit->selectAll();
	}
	setError(m_errorLabel, QString());
}

void CSVImportConfigure::skipPressed()
{
	done(m_skippedResponseCode);
}

void CSVImportConfigure::okPressed()
{
	if (isNewType()) {
		QString typeName = m_dataTypeEdit->text().trimmed();
		if (typeName.isEmpty()) {
			setError(m_errorLabel, "Type a name for the new entry type.");
			m_dataTypeEdit->setFocus();
		} else if (m_usedTypeNames.contains(typeName)) {
			setError(m_errorLabel, QString("There\u2019s already an entry type called \u201c%1\u201d. "
						       "Choose it above instead.").arg(typeName));
			m_dataTypeEdit->setFocus();
		} else {
			m_dataTypeEdit->setText(typeName);
			done(QDialog::Accepted);
		}
	} else {
		done(QDialog::Accepted);
	}
}

QString CSVImportConfigure::selectedType(bool &isNew)
{
	isNew = isNewType();
	if (isNew) {
		return m_dataTypeEdit->text();
	} else {
		return m_dataTypeChoice->currentData();
	}
}

void CSVImportConfigure::cancelPressed()
{
	done(QDialog::Rejected);
}

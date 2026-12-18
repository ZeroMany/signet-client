#include "csvimporter.h"
#include "signetapplication.h"

#include <QWidget>
#include <QFileDialog>
#include <QFileInfo>
#include <QBuffer>
#include <QSet>

#include "qtcsv/reader.h"
#include "esdb.h"
#include "esdbtypemodule.h"
#include "csvimportconfigure.h"
#include "generictypedesc.h"
#include "esdbgenericmodule.h"
#include "unzip.h"
#include "generic.h"

#include <QStandardPaths>

CSVImporter::CSVImporter(QList<esdbTypeModule *> typeModules,
	QWidget *parent) :
	DatabaseImporter(parent),
	m_parent(parent),
	m_typeModules(typeModules)
{

}

void CSVImporter::failedToOpenCSVDialogFinished(int rc)
{
	Q_UNUSED(rc);
	done(false);
}

struct csvData {
	QString basename;
	QString filename;
	QList<QStringList> data;
};

void CSVImporter::start()
{
	QFileDialog fd(m_parent, "Import from CSV");
	QStringList filters;
	filters.append("CSV archive (*.zip)");
	filters.append("CSV file (*.csv *.txt)");
	filters.append("*");
	QString documentsPath = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
	fd.setNameFilters(filters);
	fd.setDirectory(documentsPath);
	fd.setFileMode(QFileDialog::AnyFile);
	fd.setAcceptMode(QFileDialog::AcceptOpen);
	fd.exec();
	QStringList sl = fd.selectedFiles();
	if (sl.empty()) {
		done(false);
		return;
	}

	QList<csvData *> csvDataList;
	QSet<QString> usedTypeNames;

	for (auto m : m_typeModules) {
		usedTypeNames.insert(m->name());
	}

	for (auto fn : sl) {
		QFile *csvFile = new QFile(fn);
		QFileInfo csvFileInfo(*csvFile);
		QString csvBasename = csvFileInfo.baseName();
		QString csvFilename = csvFileInfo.fileName();
		QString csvSuffix = csvFileInfo.suffix();
		if (csvSuffix == "zip") {
			csvFile->deleteLater();
			csvFile = nullptr;
			unzFile unzFile = unzOpen(fn.toLatin1().data());
			if (unzFile == nullptr) {
				SignetApplication::messageBoxError(QMessageBox::Warning,
						"Import from CSV",
						"Couldn\u2019t open the zip file",
						m_parent);
				done(false);
				return;
			}
			if (UNZ_OK != unzGoToFirstFile(unzFile)) {
				unzClose(unzFile);
				SignetApplication::messageBoxError(QMessageBox::Warning,
						"Import from CSV",
						"Couldn\u2019t read the zip file",
						m_parent);
				done(false);
				return;
			}
			while(1) {
				QByteArray filename(256, 0);
				unz_file_info finfo;
				unzGetCurrentFileInfo(unzFile, &finfo,
						filename.data(),
						filename.size(),
						NULL, 0, NULL, 0);
				QFile zipInnerFile(QString::fromLatin1(filename));
				QFileInfo zipInnerFileInfo(zipInnerFile);

				if (!zipInnerFileInfo.suffix().compare("csv", Qt::CaseInsensitive) ||
					!zipInnerFileInfo.suffix().compare("txt", Qt::CaseInsensitive)) {
					// The size comes from the zip file, so check it before
					// trusting it: a file claiming a huge size could
					// otherwise overflow the buffer.
					const uLong maxCsvSize = 50 * 1024 * 1024;
					QByteArray contents;
					bool readOk = finfo.uncompressed_size <= maxCsvSize &&
						unzOpenCurrentFile(unzFile) == UNZ_OK;
					if (readOk) {
						contents.resize(static_cast<int>(finfo.uncompressed_size));
						int n = contents.size() ?
							unzReadCurrentFile(unzFile, contents.data(), static_cast<unsigned>(contents.size())) : 0;
						readOk = (unzCloseCurrentFile(unzFile) == UNZ_OK) && n == contents.size();
					}
					if (!readOk) {
						unzClose(unzFile);
						SignetApplication::messageBoxError(QMessageBox::Warning,
								"Import from CSV",
								"A file in the zip is damaged or larger than 50 MB",
								m_parent);
						done(false);
						return;
					}

					QtCSV::Reader reader;
					QBuffer buffer(&contents);
					csvData *d = new csvData();
					d->basename = zipInnerFileInfo.baseName();
					d->filename = csvFilename + ":" + zipInnerFileInfo.filePath();
					d->data = reader.readToList(buffer);
					if (d->data.length() >= 2) {
						csvDataList.push_back(d);
					}
				}

				int rc = unzGoToNextFile(unzFile);
				if (rc == UNZ_END_OF_LIST_OF_FILE) {
					break;
				} else if (rc != UNZ_OK) {
					unzClose(unzFile);
					SignetApplication::messageBoxError(QMessageBox::Warning,
							"Import from CSV",
							"Couldn\u2019t read the zip file",
							m_parent);
					done(false);
					return;
				}
			}
			unzClose(unzFile);
		} else {
			QString csvBasename = csvFileInfo.baseName();
			if (!csvFile->open(QFile::ReadOnly)) {
				csvFile->deleteLater();
				auto mb = SignetApplication::messageBoxError(QMessageBox::Warning,
						"Import from CSV",
						"Couldn\u2019t open the CSV file",
						m_parent);
				connect(mb, SIGNAL(finished(int)), this, SLOT(failedToOpenCSVDialogFinished(int)));
				return;
			}
			QtCSV::Reader reader;
			csvData *d = new csvData();
			d->basename = csvBasename;
			d->filename = csvFilename;
			d->data = reader.readToList(*csvFile);
			csvFile->deleteLater();
			csvFile = nullptr;
			if (d->data.length() < 2) {
				SignetApplication::messageBoxError(QMessageBox::Warning,
						"Import from CSV",
						"There\u2019s nothing to import in this file",
						m_parent);
				delete d;
				done(false);
				return;
			} else {
				csvDataList.push_back(d);
			}
		}
	}

	genericTypeDesc *typeDesc = new genericTypeDesc(-1);
	typeDesc->typeId = generic::invalidTypeId;
	auto tempGenericModule = new esdbGenericModule(typeDesc);
	m_db = new database();

	for (auto csvData : csvDataList) {
		esdbTypeModule *module = nullptr;
		CSVImportConfigure *config = new CSVImportConfigure(this, usedTypeNames, csvData->basename, csvData->filename, m_parent);
		config->setWindowModality(Qt::WindowModal);
		config->setWindowTitle("Import from CSV");
		int rc = config->exec();
		if (rc == QDialog::Rejected) {
			config->deleteLater();
			done(false);
			return;
		} else if (rc == CSVImportConfigure::m_skippedResponseCode) {
			config->deleteLater();
			continue;
		}
		bool isNew;
		QString name = config->selectedType(isNew);
		config->deleteLater();

		for (auto m : m_typeModules) {
			if (m->name() == name) {
				module = m;
				break;
			}
		}
		if (!module) {
			module = tempGenericModule;
		}
		if (!usedTypeNames.contains(name)) {
			usedTypeNames.insert(name);
		}
		databaseType *dbType = nullptr;
		auto iter = m_db->find(name);
		if (iter != m_db->end()) {
			dbType = *iter;
		} else {
			dbType = new databaseType();
			m_db->insert(name, dbType);
		}
		auto csvIter = csvData->data.begin();
		auto header = *(csvIter++);

		for (; csvIter != csvData->data.end(); csvIter++) {
			QVector<genericField> fields;
			QStringList row = *csvIter;
			for (int j = 0; j < row.length() && j < header.length(); j++) {
				fields.append(genericField(header.at(j),"", row.at(j)));
			}
			esdbEntry *ent = module->decodeEntry(fields);
			if (ent) {
				dbType->append(ent);
			}
		}
	}
	done(true);
}

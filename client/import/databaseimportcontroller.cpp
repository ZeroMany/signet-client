#include "databaseimportcontroller.h"
#include "databaseimporter.h"
#include "esdb.h"
#include "signetapplication.h"
#include "account.h"
#include "entryrenamedialog.h"
#include "loggedinwidget.h"
#include "buttonwaitwidget.h"
#include "generictypedesc.h"
#include "generic.h"
#include "generictext.h"
#include "pagewidgets.h"
#include "paneldialog.h"
#include "theme.h"
#include "themebutton.h"

#include <QPushButton>
#include <QDialog>
#include <QProgressBar>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QStackedWidget>

DatabaseImportController::DatabaseImportController(DatabaseImporter *importer, LoggedInWidget *parent, bool useUpdateUids) :
	QObject(parent),
	m_loggedInWidget(parent),
	m_importer(importer),
	m_overwriteAll(false),
	m_skipAll(false),
	m_updatePending(false),
	m_useUpdateUids(useUpdateUids),
	m_importProgressDialog(nullptr),
	m_importProgressStack(nullptr),
	m_conflictResponse(CONFLICT_RESPONSE_NONE),
	m_importCancel(false),
	m_importState(IMPORT_STATE_NO_SOURCE),
	m_typeIdMapBuilt(false)
{
	importer->setParent(this);
	connect(m_importer, SIGNAL(done(bool)), this, SLOT(importDone(bool)));
	SignetApplication *app = SignetApplication::get();
	connect(app, SIGNAL(signetdevCmdResp(signetdevCmdRespInfo)),
		this, SLOT(signetdevCmdResp(signetdevCmdRespInfo)));
	connect(this, SIGNAL(entryCreated(QString,esdbEntry*)),
		parent, SLOT(entryCreated(QString,esdbEntry*)));
	connect(this, SIGNAL(entryChanged(int)),
		parent, SLOT(entryChanged(int)));
}

void DatabaseImportController::conflictResponse()
{
	m_importProgressStack->setCurrentIndex(0);
	while (!nextEntry()) advanceDbTypeIter();
}

void DatabaseImportController::advanceDbTypeIter()
{
	m_conflictResponse = CONFLICT_RESPONSE_NONE;
	switch (m_importState) {
	case IMPORT_STATE_CONFLICT_RESOLUTION: {
		DatabaseImporter::databaseType *t = m_dbIter.value();
		m_dbTypeIter++;
		if (m_dbTypeIter == t->end()) {
			m_dbIter++;
			if (m_dbIter == m_db->end()) {
				m_dbIter = m_db->begin();
			}
			if (m_dbIter == m_dbIterStart) {
				m_dbIter = m_db->end();
			} else {
				t = m_dbIter.value();
				m_dbTypeIter = t->begin();
			}
		}
		break;
	}
	case IMPORT_STATE_WRITING: {
		m_importIndex++;
	} break;
	default:
		break;
	}
}

// The name people know the source by.
QString DatabaseImportController::sourceName()
{
	QString name = m_importer->databaseTypeName();
	if (name.startsWith("KeePass")) {
		return QString("KeePass");
	} else if (name.startsWith("Pass")) {
		return QString("pass");
	}
	return name;
}

void DatabaseImportController::importPageShown(int page)
{
	QString source = sourceName();
	// Only the page shown counts for the size, so a short page doesn't scroll.
	for (int i = 0; i < m_importProgressStack->count(); i++) {
		QSizePolicy::Policy p = i == page ? QSizePolicy::Preferred : QSizePolicy::Ignored;
		m_importProgressStack->widget(i)->setSizePolicy(p, p);
	}
	m_importProgressStack->adjustSize();
	ThemeButton *cancel = m_importProgressDialog->cancelButton();
	ThemeButton *primary = m_importProgressDialog->primaryButton();
	cancel->setVisible(page == 0 || page == 1);
	cancel->setText(page == 1 ? "Stop importing" : "Cancel");
	primary->setVisible(page == 3);
	switch (page) {
	case 1:
		m_importProgressDialog->setTitle("Already on your Signet");
		m_importProgressDialog->setSubtitle("Choose what to do with it. The \u201call\u201d choices "
						    "answer for the rest of this import too.");
		break;
	case 3: {
		m_importProgressDialog->setTitle("Import finished");
		// Entry types made for the entries don't count as entries.
		int count = 0;
		for (esdbEntry *e : m_importEntries) {
			if (e->type != ESDB_TYPE_GENERIC_TYPE_DESC) {
				count++;
			}
		}
		if (!count) {
			m_importProgressDialog->setSubtitle(QString("Nothing new came from %1.").arg(source));
			m_importDoneText->setText("Every entry was skipped, so your Signet is as it was.");
		} else {
			m_importProgressDialog->setSubtitle(count == 1 ?
							    QString("Imported 1 entry from %1.").arg(source) :
							    QString("Imported %1 entries from %2.").arg(count).arg(source));
			m_importDoneText->setText("They\u2019re on your Signet now, in the list with the rest.");
		}
		primary->setFocus();
		break;
	}
	default:
		m_importProgressDialog->setTitle("Importing from " + source);
		m_importProgressDialog->setSubtitle("Entries go to your Signet one at a time.");
		break;
	}
}

bool DatabaseImportController::iteratorsAtEnd()
{
	if (m_dbIter == m_db->end()) {
		return true;
	}
	DatabaseImporter::databaseType *t = m_dbIter.value();
	if (m_dbTypeIter == t->end()) {
		return true;
	}
	return false;
}

void DatabaseImportController::importFinished(int code)
{
	Q_UNUSED(code);
	switch(m_importState) {
	case IMPORT_STATE_CONFLICT_RESOLUTION:
		m_importState = IMPORT_STATE_CONFLICT_RESOLUTION_CANCEL;
		done(true);
		break;
	case IMPORT_STATE_WRITING:
		m_importState = IMPORT_STATE_WRITE_CANCEL;
		done(true);
		break;
	default:
		break;
	}
	m_importProgressDialog->deleteLater();
	m_importProgressDialog = nullptr;
}

void DatabaseImportController::importCancel()
{
	m_importCancel = true;
}

bool DatabaseImportController::nextEntry()
{
	if (m_importState == IMPORT_STATE_WRITING) {
		m_importProgressStack->setCurrentIndex(0);
		if (m_importIndex == m_importEntries.size() || m_importCancel) {
			if (m_importCancel) {
				m_importState = IMPORT_STATE_WRITE_CANCEL;
			} else {
				m_importState = IMPORT_STATE_WRITE_COMPLETE;
				m_importProgressStack->setCurrentIndex(3);
				return true;
			}
			done(true);
			m_importProgressDialog->done(QDialog::Accepted);
			return true;
		}
		m_entry = m_importEntries[m_importIndex];
		m_typeName = m_importTypenames[m_importIndex];
		QString fullTitle = m_entry->getFullTitle();
		if (m_useUpdateUids) {
			if (m_importIndex == 0) {
				m_importProgressStack->setCurrentIndex(2);
			}
		} else {
			m_importProgressStack->setCurrentIndex(2);
		}

		m_importProgressBar->setMinimum(0);
		m_importProgressBar->setMaximum(m_importEntries.size());
		m_importProgressLabel->setText(QString("Imported %1 of %2 entries").arg(m_importIndex).arg(m_importEntries.size()));
		m_importProgressBar->setValue(m_importIndex);

		block blk;
		m_entry->toBlock(&blk);
		if (m_useUpdateUids) {
			::signetdev_update_uids(nullptr, &m_signetdevCmdToken,
						m_entry->id,
						blk.data.size(),
						(const u8 *)blk.data.data(),
						(const u8 *)blk.mask.data(), m_importEntries.size() - m_importIndex - 1);
		} else {
			::signetdev_update_uid(nullptr, &m_signetdevCmdToken,
					       m_entry->id,
					       blk.data.size(),
					       (const u8 *)blk.data.data(),
					       (const u8 *)blk.mask.data());
		}
		m_updatePending = true;
		return true;
	} else if (m_importState == IMPORT_STATE_CONFLICT_RESOLUTION) {
		if (iteratorsAtEnd()) {
			m_importState = IMPORT_STATE_WRITING;
			m_importIndex = -1; //Will be incremented to 0 by advance function
			return false;
		}
		QString typeName = m_dbIter.key();
		if (typeName != "Data types" && m_typeIdMapBuilt == false) {
				m_typeIdMapBuilt = true;
				auto iter = m_db->find("Data types");
				if (iter != m_db->end()) {
					for (auto e : *iter.value()) {
						auto gt = static_cast<genericTypeDesc *>(e);
						m_typeIdMap.insert(e->getTitle(), gt->typeId);
					}
				}
				const std::vector<esdbGenericModule *> &gm = m_loggedInWidget->getGenericModules();
				for (auto m : gm) {
					if (m->name() == typeName) {
						m_typeIdMap.insert(m->name(), m->typeId());
						break;
					}
				}
		}
		m_importProgressStack->setCurrentIndex(1);
		esdbEntry *importEntry = *m_dbTypeIter;
		const esdbEntry *existingEntry = m_loggedInWidget->findEntry(typeName, importEntry->getFullTitle());

		bool overwrite = false;

		if (existingEntry && m_overwriteAll) {
			overwrite = true;
		} else if (existingEntry && m_skipAll) {
			return false;
		} else if (existingEntry) {
			QString fullTitle = importEntry->getFullTitle();
			if (fullTitle.at(0) == '/') {
				fullTitle.remove(0, 1);
			}
			if (m_conflictResponse == CONFLICT_RESPONSE_NONE) {
				int number = m_dbTypeIter - m_dbIter.value()->begin() + 1;
				QString conflictText = QString("\u201c%1\u201d is already on your Signet (%2, entry %3 of %4).")
							.arg(fullTitle, m_dbIter.key()).arg(number).arg(m_dbIter.value()->size());
				m_importConflictLabel->setText(conflictText);
				m_importProgressStack->setCurrentIndex(1);
				return true;
			} else {
				if (m_conflictResponse == CONFLICT_RESPONSE_OVERWRITE_ALL) {
					m_overwriteAll = true;
				}
				if (m_conflictResponse == CONFLICT_RESPONSE_CANCEL) {
					m_importState = IMPORT_STATE_CONFLICT_RESOLUTION_CANCEL;
					done(true);
					m_importProgressDialog->done(QDialog::Accepted);
					return true;
				}

				if (m_conflictResponse == CONFLICT_RESPONSE_OVERWRITE || m_conflictResponse == CONFLICT_RESPONSE_OVERWRITE_ALL) {
					overwrite = true;
				} else if (m_conflictResponse == CONFLICT_RESPONSE_RENAME) {
					EntryRenameDialog *d = new EntryRenameDialog(importEntry->getTitle(), m_loggedInWidget);
					d->setWindowTitle("Import from " + sourceName());
					d->exec();
					if (d->isOkayPressed()) {
						importEntry->setTitle(d->newName());
						d->deleteLater();
						return nextEntry();
					} else {
						d->deleteLater();
						return false;
					}
				} else {
					return false;
				}
			}
		}
		if (overwrite) {
			importEntry->id = existingEntry->id;
		} else {
			importEntry->id = m_loggedInWidget->getUnusedId(m_reservedIds);
			m_reservedIds.insert(importEntry->id);
			//TODO handle when no ID's available
		}

		QString fullTitle = importEntry->getFullTitle();
		if (fullTitle.at(0) == '/') {
			fullTitle.remove(0, 1);
		}

		if (importEntry->type == ESDB_TYPE_GENERIC) {
			generic *g = static_cast<generic *>(importEntry);
			if (g->typeId == generic::invalidTypeId) {
				auto iter = m_typeIdMap.find(typeName);
				if (iter == m_typeIdMap.end()) {
					int newId = m_loggedInWidget->getUnusedId(m_reservedIds);
					m_reservedIds.insert(newId);
					genericTypeDesc *typeDesc = new genericTypeDesc(newId);
					typeDesc->typeId = m_loggedInWidget->getUnusedTypeId(m_reservedTypeIds);
					m_reservedTypeIds.insert(typeDesc->typeId);
					typeDesc->name = typeName;

					//TODO: Ideally we shouldn't base the type description on a single entry
					QVector<genericField> fields;
					g->typeId = typeDesc->typeId;
					g->getFields(fields);
					for (auto f : fields) {
						fieldSpec fs;
						fs.name = f.name;
						fs.type = f.type;
						typeDesc->fields.push_back(fs);
					}
					m_importEntries.push_back(typeDesc);
					m_importTypenames.push_back("Data types");
					m_importOverwrite.push_back(false);
					m_typeIdMap.insert(typeName, typeDesc->typeId);
				} else {
					g->typeId = iter.value();
				}
			}
		} else if (importEntry->type == ESDB_TYPE_GENERIC_TYPE_DESC) {
			genericTypeDesc *gt = static_cast<genericTypeDesc *>(importEntry);
			if (overwrite) {
				const genericTypeDesc *gtExisting = static_cast<const genericTypeDesc *>(existingEntry);
				gt->typeId = gtExisting->typeId;
			} else {
				gt->typeId = m_loggedInWidget->getUnusedTypeId(m_reservedTypeIds);
				m_reservedTypeIds.insert(gt->typeId);
			}
		}
		m_importEntries.push_back(importEntry);
		m_importTypenames.push_back(m_dbIter.key());
		m_importOverwrite.push_back(overwrite);
		return false;
	} else {
		return false;
	}
}

void DatabaseImportController::buttonCanceled()
{
	m_importProgressStack->setCurrentIndex(0);
	::signetdev_cancel_button_wait();
	m_importState = IMPORT_STATE_WRITE_CANCEL;
	m_importProgressDialog->done(QDialog::Rejected);
}

void DatabaseImportController::buttonTimeout()
{
	m_importProgressStack->setCurrentIndex(0);
	m_importState = IMPORT_STATE_WRITE_CANCEL;
	m_importProgressDialog->done(QDialog::Rejected);
}

void DatabaseImportController::importDone(bool success)
{
	if (success) {
		m_importState = IMPORT_STATE_READING;
		m_db = m_importer->getDatabase();
		m_dbIter = m_db->begin();
		m_dbIterStart = m_db->begin();
		for (;m_dbIter != m_db->end(); m_dbIter++) {
			if (m_dbIter.key() == "Data types") {
				m_dbIterStart = m_dbIter;
				break;
			}
		}
		if (m_dbIter == m_db->end()) {
			m_dbIter = m_db->begin();
		}

		QString source = sourceName();
		m_importProgressDialog = new PanelDialog("Importing from " + source, "folder",
							 "Entries go to your Signet one at a time.",
							 m_loggedInWidget);
		m_importProgressDialog->setWindowTitle("Import from " + source);
		m_importProgressDialog->setWindowModality(Qt::WindowModal);
		m_importProgressStack = new QStackedWidget();
		m_importProgressDialog->body()->addWidget(m_importProgressStack);
		connect(m_importProgressDialog, SIGNAL(finished(int)), this, SLOT(importFinished(int)));

		// 0: how far it got.
		QWidget *progressWidget = new QWidget();
		QVBoxLayout *vbox = new QVBoxLayout(progressWidget);
		vbox->setContentsMargins(0, 0, 0, 0);
		vbox->setSpacing(Theme::px(7));
		vbox->setAlignment(Qt::AlignTop);
		m_importProgressDialog->beginParts(vbox);
		m_importProgressBar = m_importProgressDialog->addProgress("Importing entries\u2026", &m_importProgressLabel);
		m_importProgressDialog->addSpacing(12);
		m_importProgressDialog->addText("Keep the Signet plugged in.");
		m_importProgressDialog->endSection();
		m_importProgressStack->addWidget(progressWidget);

		// 1: an entry with the same name is already there.
		QWidget *conflictWidget = new QWidget();
		vbox = new QVBoxLayout(conflictWidget);
		vbox->setContentsMargins(0, 0, 0, 0);
		vbox->setSpacing(Theme::px(7));
		vbox->setAlignment(Qt::AlignTop);
		m_importProgressDialog->beginParts(vbox);
		m_importConflictLabel = m_importProgressDialog->addText(QString());
		Theme::styleLabel(m_importConflictLabel, 14, 500, Theme::colors().text);
		m_importProgressDialog->addSpacing(8);
		m_importProgressDialog->endSection();
		struct Choice {
			const char *title;
			const char *text;
			const char *one;
			const char *one_slot;
			const char *all;
			const char *all_slot;
		};
		const Choice choices[] = {
			{"Keep the one on the Signet", "Leave this entry out of the import.",
			 "Skip", SLOT(skipConflictResponse()), "Skip all", SLOT(skipAllConflictResponse())},
			{"Replace it", "Write the imported entry over the one on the Signet.",
			 "Replace", SLOT(overwriteConflictResponse()), "Replace all", SLOT(overwriteAllConflictResponse())},
			{"Keep both", "Import this entry under another name.",
			 "Rename\u2026", SLOT(renameConflictResponse()), nullptr, nullptr},
		};
		for (int i = 0; i < 3; i++) {
			const Choice &ch = choices[i];
			PageUi::SettingRow *row = new PageUi::SettingRow(i < 2);
			QHBoxLayout *hl = new QHBoxLayout(row);
			hl->setContentsMargins(0, Theme::px(12), 0, Theme::px(12));
			hl->setSpacing(Theme::px(10));
			QVBoxLayout *words = new QVBoxLayout();
			words->setSpacing(Theme::px(2));
			words->addWidget(PageUi::makeLabel(ch.title, 14, 600, Theme::colors().text));
			words->addWidget(PageUi::makeLabel(ch.text, 13, 400, Theme::colors().textSoft));
			hl->addLayout(words, 1);
			if (ch.all) {
				ThemeButton *all = PageUi::rowButton(ch.all, ThemeButton::Plain);
				hl->addWidget(all, 0, Qt::AlignVCenter);
				connect(all, SIGNAL(clicked()), this, ch.all_slot);
			}
			ThemeButton *one = PageUi::rowButton(ch.one);
			hl->addWidget(one, 0, Qt::AlignVCenter);
			connect(one, SIGNAL(clicked()), this, ch.one_slot);
			vbox->addWidget(row);
		}
		m_importProgressStack->addWidget(conflictWidget);

		// 2: waiting for the button before the first write.
		QWidget *waitPage = new QWidget();
		vbox = new QVBoxLayout(waitPage);
		vbox->setContentsMargins(0, 0, 0, 0);
		m_buttonWaitWidget = new ButtonWaitWidget("start importing from " + source, true);
		vbox->addWidget(m_buttonWaitWidget);
		vbox->addStretch(1);
		m_importProgressStack->addWidget(waitPage);
		connect(m_buttonWaitWidget, SIGNAL(timeout()), this, SLOT(buttonTimeout()));
		connect(m_buttonWaitWidget, SIGNAL(canceled()), this, SLOT(buttonCanceled()));

		// 3: done.
		QWidget *importCompleteWidget = new QWidget();
		vbox = new QVBoxLayout(importCompleteWidget);
		vbox->setContentsMargins(0, 0, 0, 0);
		vbox->setAlignment(Qt::AlignTop);
		m_importProgressDialog->beginParts(vbox);
		m_importDoneText = m_importProgressDialog->addText(QString());
		m_importProgressDialog->endSection();
		m_importProgressStack->addWidget(importCompleteWidget);

		// The buttons at the bottom change with the page.
		ThemeButton *cancel = m_importProgressDialog->cancelButton();
		disconnect(cancel, SIGNAL(clicked()), m_importProgressDialog, SLOT(reject()));
		connect(cancel, &ThemeButton::clicked, this, [this]() {
			if (m_importProgressStack->currentIndex() == 1) {
				cancelConflictResponse();
			} else {
				importCancel();
			}
		});
		m_importProgressDialog->setPrimary("Done");
		connect(m_importProgressDialog->primaryButton(), SIGNAL(clicked()), m_importProgressDialog, SLOT(accept()));
		connect(m_importProgressStack, &QStackedWidget::currentChanged, this, [this](int page) {
			importPageShown(page);
		});
		m_importProgressDialog->finish(600, 480, 320);

		m_importProgressStack->setCurrentIndex(0);
		importPageShown(0);

		m_importProgressDialog->show();

		DatabaseImporter::databaseType *t = m_dbIter.value();
		m_dbTypeIter = t->begin();
		m_importState = IMPORT_STATE_CONFLICT_RESOLUTION;
		m_overwriteAll = false;
		m_skipAll = false;
		while (!nextEntry()) advanceDbTypeIter();
	} else {
		delete m_importer;
		m_importer = NULL;
		m_importState = IMPORT_STATE_NO_SOURCE;
		done(false);
	}
}

void DatabaseImportController::start()
{
	m_importer->start();
}

void DatabaseImportController::signetdevCmdResp(signetdevCmdRespInfo info)
{
	int code = info.resp_code;

	if (m_signetdevCmdToken != info.token) {
		return;
	}
	m_signetdevCmdToken = -1;
	m_updatePending = false;

	m_importProgressStack->setCurrentIndex(0);

	bool overwrite = m_importOverwrite[m_importIndex];

	advanceDbTypeIter();

	switch (code) {
	case OKAY: {
		switch (info.cmd) {
		case SIGNETDEV_CMD_UPDATE_UIDS:
		case SIGNETDEV_CMD_UPDATE_UID:
			if (!overwrite) {
				entryCreated(m_typeName, m_entry);
			} else {
				entryChanged(m_entry->id);
			}
			while (!nextEntry()) advanceDbTypeIter();
			break;
		}
	}
	break;
	case BUTTON_PRESS_TIMEOUT:
	case BUTTON_PRESS_CANCELED:
	case SIGNET_ERROR_DISCONNECT:
	case SIGNET_ERROR_QUIT:
		while (!nextEntry()) advanceDbTypeIter();
		break;
	default: {
		abort();
	}
	break;
	}
}


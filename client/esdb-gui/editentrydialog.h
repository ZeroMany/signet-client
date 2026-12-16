#ifndef EDITENTRYDIALOG_H
#define EDITENTRYDIALOG_H

#include "signetapplication.h"

#include <QDialog>

class QAbstractButton;
class QPushButton;
class QLabel;
class ButtonWaitDialog;
class QBoxLayout;
struct esdbEntry;
struct block;
struct signetdevCmdRespInfo;

class EditEntryDialog : public QDialog
{
	Q_OBJECT
	QString m_typeName;
	int m_signetdevCmdToken;
	bool m_isOversized;
	QLabel *m_dataOversized;
	void oversizedDialog();
	ButtonWaitDialog *m_buttonWaitDialog;
	QAbstractButton *m_undoChangesButton;
	QAbstractButton *m_submitButton;
	bool m_isNew;
	bool m_changesMade;
	bool m_closeOnSave;
	QBoxLayout *m_buttons;
	void setupBase();
	void connectDevice();
	void closeEvent(QCloseEvent *event);
signals:
	void abort();
	void entryChanged(int id);
	void entryCreated(esdbEntry *);
public:
	EditEntryDialog(QString typeName, int id, QWidget *parent);
	EditEntryDialog(QString typeName, esdbEntry *ent, QWidget *parent);
protected:
	int m_id;
	bool m_settingFields;
	esdbEntry *m_entry;
	void setup(QLayout *layout);
	void setup(QWidget *widget);
	// For an editor that lays itself out: its own Save button and the
	// note shown when the entry is too big. Saving closes the window.
	void setupCustom(QAbstractButton *submit, QLabel *oversized);
	bool isNew() const
	{
		return m_isNew;
	}
	bool changesMade() const
	{
		return m_changesMade;
	}
	virtual QString entryName() = 0;
	virtual void applyChanges(esdbEntry *) = 0;
	virtual esdbEntry *createEntry(int id) = 0;
	virtual void undoChanges() = 0;
private slots:
	void submitButtonPressed();
	void undoButtonPressed();
	void submitEntryFinished(int code);
	void signetdevCmdResp(signetdevCmdRespInfo info);
	void saveOnCloseDialogFinished(int rc);
public slots:
	void edited();
	void entryNameEdited();
};

#endif // EDITENTRYDIALOG_H

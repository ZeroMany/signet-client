#ifndef OPENGENERIC_H
#define OPENGENERIC_H

#include <QDialog>
#include <QString>
#include <QStringList>
#include "signetapplication.h"

class QLineEdit;
class QPushButton;
class QString;
class CommThread;
class DatabaseField;
class PasswordEdit;
struct generic;
struct block;
struct genericTypeDesc;
class GenericFieldsEditor;
class QLabel;
class ThemeButton;
struct signetdevCmdRespInfo;

namespace EntryForm {
class IconTile;
class FolderPicker;
}

#include "genericfields.h"

#include "editentrydialog.h"

//
// New and Edit for an entry of a custom type, in the look of the Edit
// account window: a name, a folder, the type's fields and any extra
// fields. Save writes it to the Signet (one press of its button) and
// closes the window.
//
class EditGeneric : public EditEntryDialog
{
	Q_OBJECT
	QLineEdit *m_genericNameEdit;
	generic *m_generic;
	genericTypeDesc *m_typeDesc;
	GenericFieldsEditor *m_genericFieldsEditor;
	genericFields m_fields;
	QStringList m_groupList;
	EntryForm::FolderPicker *m_groupField;
	EntryForm::IconTile *m_tile;
	ThemeButton *m_saveButton;
	QLabel *m_oversized;
	void updateTile();
	virtual QString entryName();
	virtual void applyChanges(esdbEntry *);
	virtual esdbEntry *createEntry(int id);
	virtual void undoChanges();
	void setup(QString name);
	void setValues();
protected:
	void paintEvent(QPaintEvent *event) override;
private slots:
	void changed();
	void restyle();
public:
	EditGeneric(genericTypeDesc *typeDesc, int id, QString entryName, QStringList groupList, QWidget *parent = 0);
	EditGeneric(generic *generic, genericTypeDesc *typeDesc, QStringList groupList, QWidget *parent = 0);
	virtual ~EditGeneric();
};


#endif // OPENGENERIC_H

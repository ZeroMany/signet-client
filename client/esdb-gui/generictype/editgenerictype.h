#ifndef NEWGENERICTYPE_H
#define NEWGENERICTYPE_H

#include <QDialog>
#include <QString>

class QLineEdit;
class ButtonWaitDialog;
class esdbEntry;

#include "signetapplication.h"
#include "editentrydialog.h"

struct genericTypeDesc;
class GenericFieldsEditor;
class genericFields;
class QLabel;
class ThemeButton;
namespace EntryForm {
class IconTile;
}

//
// New entry type and Edit entry type, in the look of the Edit account
// window: the type's name and its fields. Save writes it to the Signet
// (one press of its button) and closes the window.
//
class EditGenericType : public EditEntryDialog
{
	Q_OBJECT
	QLineEdit *m_typeNameEdit;
	ThemeButton *m_saveButton;
	QLabel *m_oversized;
	EntryForm::IconTile *m_tile;
	void updateTile();
	QString entryName();
	void applyChanges(esdbEntry *);
	esdbEntry *createEntry(int id);
	void undoChanges();
	genericTypeDesc *m_genericTypeDesc;
	GenericFieldsEditor *m_genericFieldsEditor;
	void copyFromGenericFields(genericTypeDesc *g, const genericFields &gf);
	void copyToGenericFields(const genericTypeDesc *g, genericFields &gf);
	void setup(QString name);
	u16 m_typeId;
protected:
	void paintEvent(QPaintEvent *event) override;
private slots:
	void changed();
	void restyle();
public:
	EditGenericType(int id, u16 typeId, const QString &name, QWidget *parent);
	EditGenericType(genericTypeDesc *g, QWidget *parent);
};

#endif // NEWGENERICTYPE_H

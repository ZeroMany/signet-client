#ifndef TYPEDESCEDIT_H
#define TYPEDESCEDIT_H

#include "genericfieldedit.h"

namespace EntryForm {
class ChoiceBox;
}

// A field of an entry type: its name and the kind of value it holds.
class typeDescEdit : public genericFieldEdit
{
	EntryForm::ChoiceBox *m_typeEditCombo;
public:
	typeDescEdit(const QString &name, bool canRemove, bool secretField, QWidget *parent = nullptr);
	QString toString() const;
	void fromString(const QString &s);
	QString type()
	{
		return QString("Text");
	}
	// The kinds of value a field can hold, as the type menus list them.
	static void addFieldTypes(EntryForm::ChoiceBox *box);
};

#endif // TYPEDESCEDIT_H

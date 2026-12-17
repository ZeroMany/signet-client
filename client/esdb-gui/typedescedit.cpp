#include "typedescedit.h"

#include "entryform.h"

typeDescEdit::typeDescEdit(const QString &name, bool canRemove, bool secretField, QWidget *parent) :
    genericFieldEdit(name, secretField, parent)
{
	m_enableHideCheckbox = false;
	m_typeEditCombo = new EntryForm::ChoiceBox(displayName() + ", kind of field");
	addFieldTypes(m_typeEditCombo);
	connect(m_typeEditCombo, SIGNAL(choiceChanged()),
        this, SIGNAL(edited()));
	createWidget(canRemove, m_typeEditCombo, false);
}

void typeDescEdit::addFieldTypes(EntryForm::ChoiceBox *box)
{
	box->addChoice("Text", "Text");
	box->addChoice("Secret text", ".Text");
	box->addChoice("Text block", "Text block");
	box->addChoice("Number", "Integer");
}

QString typeDescEdit::toString() const
{
	return m_typeEditCombo->currentData();
}

void typeDescEdit::fromString(const QString &s)
{
	m_typeEditCombo->setCurrentData(s);
}

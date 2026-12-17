#ifndef INTEGERFIELDEDIT_H
#define INTEGERFIELDEDIT_H

#include "genericfieldedit.h"

class QLineEdit;

// A whole number. The box takes digits and a leading minus, and can be
// left empty.
class integerFieldEdit : public genericFieldEdit
{
	QLineEdit *m_numberEdit;
	void showContent();
	void hideContent();
public:
	integerFieldEdit(const QString &name, bool canRemove, bool secretField, QWidget *parent = nullptr);
	QString toString() const;
	void fromString(const QString &s);
	QString type()
	{
		// A secret field keeps its dot, so it stays hidden next time.
		return QString(isSecretField() ? ".Integer" : "Integer");
	}
};

#endif // INTEGERFIELDEDIT_H

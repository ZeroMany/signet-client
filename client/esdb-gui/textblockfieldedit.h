#ifndef TEXTBLOCKFIELDEDIT_H
#define TEXTBLOCKFIELDEDIT_H

#include "genericfieldedit.h"

class QTextEdit;

class textBlockFieldEdit : public genericFieldEdit
{
	QTextEdit *m_textEdit;
public:
	textBlockFieldEdit(const QString &name, bool canRemove, bool secretField, QWidget *parent = nullptr);
	QString toString() const;
	void fromString(const QString &s);
	QString type()
	{
		// A secret field keeps its dot, so it stays hidden next time.
		return QString(isSecretField() ? ".Text block" : "Text block");
	}
};

#endif // TEXTBLOCKFIELDEDIT_H

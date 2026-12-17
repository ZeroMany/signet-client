#include "integerfieldedit.h"

#include <QLineEdit>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QString>

integerFieldEdit::integerFieldEdit(const QString &name, bool canRemove, bool secretField, QWidget *parent) :
    genericFieldEdit(name, secretField, parent)
{
	m_numberEdit = new QLineEdit();
	m_numberEdit->setValidator(new QRegularExpressionValidator(QRegularExpression("-?[0-9]*"), m_numberEdit));
	connect(m_numberEdit, SIGNAL(textEdited(QString)),
		this, SIGNAL(edited()));
	connect(m_numberEdit, SIGNAL(editingFinished()),
		this, SIGNAL(editingFinished()));
	createWidget(canRemove, m_numberEdit);
}

void integerFieldEdit::showContent()
{
	m_numberEdit->setEchoMode(QLineEdit::Normal);
}

void integerFieldEdit::hideContent()
{
	m_numberEdit->setEchoMode(QLineEdit::Password);
}

QString integerFieldEdit::toString() const
{
	return m_numberEdit->text();
}

void integerFieldEdit::fromString(const QString &s)
{
	m_numberEdit->setText(s.trimmed());
}

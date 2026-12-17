#ifndef GENERICFIELDSEDITOR_H
#define GENERICFIELDSEDITOR_H

#include <QObject>
#include <QWidget>
#include <QMap>
#include <QString>
#include "genericfields.h"
#include "generictypedesc.h"

class genericFieldEdit;
class QLabel;
class QLineEdit;
class QVBoxLayout;
class ThemeButton;
namespace EntryForm {
class ChoiceBox;
}

class GenericFieldsEditor : public QWidget
{
	Q_OBJECT
	QList<fieldSpec> m_requiredFieldSpecs;
	QMap<QString, genericFieldEdit *> m_extraFields;
	QWidget *m_requiredFieldsWidget;
	QWidget *m_extraFieldsWidget;
	QVBoxLayout *m_extraLayout;
	QLabel *m_extraHelp;
	ThemeButton *m_newFieldAddButton;
	QLineEdit *m_newFieldNameEdit;
	EntryForm::ChoiceBox *m_newFieldTypeCombo;
	bool m_descEdit;
	QWidget *m_tabStart;
	bool hasField(const QString &name) const;

	virtual genericFieldEdit *createFieldEdit(QString name, QString type, bool canRemove);
	genericFieldEdit *addNewField(QString name, QString type);
	// The fields in the order they were added, which is the order
	// they're saved in.
	QList<genericFieldEdit *> m_fieldOrder;
protected:
	QMap<QString, genericFieldEdit *> m_fieldEditMap;
public:
	GenericFieldsEditor(QList<fieldSpec> requiredFieldSpecs,
	                    QWidget *parent = nullptr, bool descEdit = false);
	void loadFields(genericFields &fields);
	void saveFields(genericFields &fields);
	// Tab goes from before through the fields as they're shown, then to
	// adding a field. Call it once the editor is in its window.
	void fixTabOrder(QWidget *before = nullptr);
signals:
	void edited();
public slots:
	void addNewFieldUI();
	void newFieldNameEdited(QString);
	void removeField(QString name);
private slots:
	void restyle();
};

#endif // GENERICFIELDSEDITOR_H

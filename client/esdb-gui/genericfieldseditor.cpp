#include "genericfieldseditor.h"
#include "genericfieldedit.h"
#include "genericfieldeditfactory.h"
#include "typedescedit.h"
#include "entryform.h"
#include "pagewidgets.h"
#include "theme.h"
#include "themebutton.h"

#include <QBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QApplication>
#include <QStringList>

using namespace EntryForm;

GenericFieldsEditor::GenericFieldsEditor(QList<fieldSpec> requiredFieldSpecs,
        QWidget *parent, bool descEdit) :
	QWidget(parent),
	m_requiredFieldSpecs(requiredFieldSpecs),
	m_descEdit(descEdit),
	m_tabStart(nullptr)
{
	const Theme::Palette &c = Theme::colors();
	QVBoxLayout *top = new QVBoxLayout(this);
	top->setAlignment(Qt::AlignTop);
	top->setContentsMargins(0, 0, 0, 0);
	top->setSpacing(Theme::px(16));

	// The fields the entry's type has
	m_requiredFieldsWidget = new QWidget();
	QVBoxLayout *rl = new QVBoxLayout(m_requiredFieldsWidget);
	rl->setAlignment(Qt::AlignTop);
	rl->setContentsMargins(0, 0, 0, 0);
	rl->setSpacing(Theme::px(16));
	top->addWidget(m_requiredFieldsWidget);

	// The fields added to this entry, or an entry type's fields
	QWidget *extra = new QWidget();
	QVBoxLayout *el = new QVBoxLayout(extra);
	el->setContentsMargins(0, Theme::px(4), 0, 0);
	el->setSpacing(Theme::px(10));
	QVBoxLayout *head = new QVBoxLayout();
	head->setSpacing(Theme::px(3));
	head->addWidget(PageUi::makeLabel(m_descEdit ? "Fields" : "Extra fields", 13, 600, c.buttonText, false));
	m_extraHelp = PageUi::makeLabel(m_descEdit ?
		"Every entry of this type has these fields, and notes. A secret field stays hidden, like a password." :
		"For anything else this entry needs. A secret field stays hidden, like a password.",
		12, 400, c.textSoft);
	head->addWidget(m_extraHelp);
	el->addLayout(head);

	m_extraFieldsWidget = new QWidget();
	m_extraLayout = new QVBoxLayout(m_extraFieldsWidget);
	m_extraLayout->setAlignment(Qt::AlignTop);
	m_extraLayout->setContentsMargins(0, 0, 0, 0);
	m_extraLayout->setSpacing(Theme::px(m_descEdit ? 8 : 16));
	m_extraFieldsWidget->hide();
	el->addWidget(m_extraFieldsWidget);

	// Adding a field: its name, its kind and Add
	QHBoxLayout *add = new QHBoxLayout();
	add->setSpacing(Theme::px(8));
	m_newFieldNameEdit = makeInput("New field name");
	m_newFieldNameEdit->setPlaceholderText(m_descEdit ? "Field name, like Expiry" : "Field name, like PIN");
	add->addWidget(m_newFieldNameEdit, 1);
	m_newFieldTypeCombo = new ChoiceBox("New field kind");
	typeDescEdit::addFieldTypes(m_newFieldTypeCombo);
	m_newFieldTypeCombo->setFixedWidth(Theme::px(160));
	add->addWidget(m_newFieldTypeCombo);
	m_newFieldAddButton = new ThemeButton("Add a field", ThemeButton::Outline);
	m_newFieldAddButton->setIconName("plus");
	m_newFieldAddButton->setMetrics(44, 11, 13, 14);
	m_newFieldAddButton->setEnabled(false);
	add->addWidget(m_newFieldAddButton);
	el->addLayout(add);
	top->addWidget(extra);

	connect(m_newFieldNameEdit, SIGNAL(returnPressed()), this, SLOT(addNewFieldUI()));
	connect(m_newFieldAddButton, SIGNAL(clicked()), this, SLOT(addNewFieldUI()));
	connect(m_newFieldNameEdit, SIGNAL(textChanged(QString)), this, SLOT(newFieldNameEdited(QString)));
	connect(Theme::Notifier::get(), SIGNAL(changed()), this, SLOT(restyle()));

	for (auto requiredFieldSpec : m_requiredFieldSpecs) {
		auto fieldEdit = createFieldEdit(requiredFieldSpec.name, requiredFieldSpec.type, false);
		rl->addWidget(fieldEdit->widget());
	}
	m_requiredFieldsWidget->setVisible(!m_requiredFieldSpecs.isEmpty());
	restyle();
}

void GenericFieldsEditor::fixTabOrder(QWidget *before)
{
	if (before) {
		m_tabStart = before;
	}
	QList<QWidget *> chain;
	if (m_tabStart) {
		chain.append(m_tabStart);
	}
	auto take = [&chain](QWidget *w) {
		if (w->focusPolicy() & Qt::TabFocus) {
			chain.append(w);
		}
	};
	for (genericFieldEdit *f : m_fieldOrder) {
		for (QWidget *w : f->widget()->findChildren<QWidget *>()) {
			take(w);
		}
	}
	take(m_newFieldNameEdit);
	take(m_newFieldTypeCombo);
	take(m_newFieldAddButton);
	for (int i = 1; i < chain.size(); i++) {
		QWidget::setTabOrder(chain.at(i - 1), chain.at(i));
	}
}

void GenericFieldsEditor::restyle()
{
	styleInput(m_newFieldNameEdit);
}

bool GenericFieldsEditor::hasField(const QString &name) const
{
	for (auto it = m_fieldEditMap.constBegin(); it != m_fieldEditMap.constEnd(); ++it) {
		if (!it.key().compare(name, Qt::CaseInsensitive)) {
			return true;
		}
	}
	return false;
}

void GenericFieldsEditor::removeField(QString name)
{
	auto it = m_fieldEditMap.find(name);
	if (it == m_fieldEditMap.end()) {
		return;
	}
	genericFieldEdit *fieldEdit = *it;
	bool hadFocus = fieldEdit->widget()->isAncestorOf(QApplication::focusWidget());
	m_fieldEditMap.remove(name);
	m_fieldOrder.removeAll(fieldEdit);
	m_extraFields.remove(name);
	m_extraLayout->removeWidget(fieldEdit->widget());
	m_extraFieldsWidget->setVisible(!m_extraFields.isEmpty());
	fieldEdit->widget()->hide();
	fieldEdit->widget()->deleteLater();
	fieldEdit->deleteLater();
	if (hadFocus) {
		m_newFieldNameEdit->setFocus();
	}
	newFieldNameEdited(m_newFieldNameEdit->text());
	emit edited();
}

void GenericFieldsEditor::newFieldNameEdited(QString val)
{
	QString name = val.trimmed();
	bool taken = !name.isEmpty() && hasField(name);
	m_newFieldAddButton->setEnabled(!name.isEmpty() && !taken);
	m_newFieldAddButton->setToolTip(taken ? QString("There's already a field called \u201C%1\u201D").arg(name) : QString());
}

genericFieldEdit *GenericFieldsEditor::addNewField(QString name, QString type)
{
	if (!type.size()) {
		type = QString("text");
	}
	auto fieldEdit = createFieldEdit(name, type, true);
	m_extraLayout->addWidget(fieldEdit->widget());
	m_extraFieldsWidget->show();
	fixTabOrder();
	return fieldEdit;
}

genericFieldEdit *GenericFieldsEditor::createFieldEdit(QString name, QString type, bool canRemove)
{
	auto *fieldEditFactory = genericFieldEditFactory::get();
	genericFieldEdit *fieldEdit = nullptr;
	if (m_descEdit) {
		fieldEdit = fieldEditFactory->generate(name, QString("type desc"), canRemove, this);
		fieldEdit->fromString(type);
	} else {
		fieldEdit = fieldEditFactory->generate(name, type, canRemove, this);
	}
	m_fieldEditMap.insert(name, fieldEdit);
	m_fieldOrder.append(fieldEdit);
	if (canRemove) {
		m_extraFields.insert(name, fieldEdit);
	}
	connect(fieldEdit, SIGNAL(edited()), this, SIGNAL(edited()));
	connect(fieldEdit, SIGNAL(remove(QString)), this, SLOT(removeField(QString)));
	return fieldEdit;
}

void GenericFieldsEditor::addNewFieldUI()
{
	QString fieldName = m_newFieldNameEdit->text().trimmed();
	if (fieldName.size() && !hasField(fieldName)) {
		m_newFieldNameEdit->clear();
		QString dataType = m_newFieldTypeCombo->currentData();
		genericFieldEdit *fieldEdit = addNewField(fieldName, dataType);
		if (m_descEdit) {
			// Ready for the next field.
			m_newFieldTypeCombo->setCurrentData("Text");
			m_newFieldNameEdit->setFocus();
		} else {
			fieldEdit->setFocus();
		}
		emit edited();
	}
}

void GenericFieldsEditor::loadFields(genericFields &fields)
{
	//Remove deleted fields
	QStringList gone;
	for (auto field : m_fieldEditMap) {
		bool fieldFound = false;
		for (int i = 0; i < fields.fieldCount(); i++) {
			if (fields.getField(i).name == field->name()) {
				fieldFound = true;
				break;
			}
		}
		if (!fieldFound) {
			for (auto spec : m_requiredFieldSpecs) {
				if (spec.name == field->name()) {
					fieldFound = true;
					break;
				}
			}
			if (!fieldFound) {
				gone.append(field->name());
			}
		}
	}
	for (const QString &name : gone) {
		removeField(name);
	}

	//Add an update existing fields
	for (int i = 0; i < fields.fieldCount(); i++) {
		auto genericField = fields.getField(i);
		if (m_fieldEditMap.count(genericField.name)) {
			auto genericFieldEdit = *m_fieldEditMap.find(genericField.name);
			genericFieldEdit->fromString(genericField.value);
		} else {
			auto fieldEdit = addNewField(genericField.name, genericField.type);
			fieldEdit->fromString(genericField.value);
		}
	}
}

void GenericFieldsEditor::saveFields(genericFields &fields)
{
	int i = 0;
	//Update and delete fields
	while (i < fields.fieldCount()) {
		auto field = fields.getField(i);
		if (m_fieldEditMap.count(field.name)) {
			auto fieldEdit = *(m_fieldEditMap.find(field.name));
			field.value = fieldEdit->toString();
			field.type = fieldEdit->type();
			fields.replaceField(i, field);
			i++;
		} else {
			fields.removeField(i);
		}
	}

	//Add new fields
	for (auto fieldEdit : m_fieldOrder) {
		int i;
		for (i = 0; i < fields.fieldCount(); i++) {
			auto field = fields.getField(i);
			if (fieldEdit->name() == field.name) {
				break;
			}
		}
		if (i == fields.fieldCount()) {
			genericField feild;
			feild.name = fieldEdit->name();
			feild.type = fieldEdit->type();
			feild.value = fieldEdit->toString();
			fields.addField(feild);
		}
	}
}

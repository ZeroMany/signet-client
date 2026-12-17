#include "editgeneric.h"
#include <QBoxLayout>
#include <QLineEdit>
#include <QLabel>
#include <QPainter>
#include <QString>

#include "signetapplication.h"
#include "generic.h"
#include "generictypedesc.h"
#include "genericfieldseditor.h"
#include "entryform.h"
#include "entryiconprovider.h"
#include "pagewidgets.h"
#include "theme.h"
#include "themebutton.h"

using namespace EntryForm;
using namespace PageUi;

extern "C" {
#include "signetdev/host/signetdev.h"
}

EditGeneric::EditGeneric(generic *generic, genericTypeDesc *typeDesc, QStringList groupList, QWidget *parent) :
	EditEntryDialog(typeDesc->name, generic, parent),
	m_generic(generic),
	m_typeDesc(typeDesc),
    m_fields(generic->fields),
	m_groupList(groupList)
{
	setup(generic->name);

	bool hasNotes = false;
	for (int i = 0; i < m_fields.fieldCount(); i++) {
		if (!m_fields.getField(i).name.compare(QString("Notes"), Qt::CaseInsensitive)) {
			hasNotes = true;
			break;
		}
	}
	if (!hasNotes) {
		genericField f;
		f.name = QString("Notes");
		f.type = QString("text block");
		f.value = QString();
		m_fields.addField(f);
	}

	m_settingFields = true;
	setValues();
	m_settingFields = false;
	updateTile();
}


EditGeneric::EditGeneric(genericTypeDesc *typeDesc, int id, QString entryName, QStringList groupList, QWidget *parent) :
	EditEntryDialog(typeDesc->name, id, parent),
	m_generic(nullptr),
	m_typeDesc(typeDesc),
	m_groupList(groupList)

{
	setup(entryName);
}

QString EditGeneric::entryName()
{
	return m_genericNameEdit->text();
}

void EditGeneric::applyChanges(esdbEntry *e)
{
	generic *g = static_cast<generic *>(e);
	g->name = entryName();
	g->fields = m_fields;
	g->typeId = m_typeDesc->typeId;
	g->path = m_groupField->folder();
	m_genericFieldsEditor->saveFields(g->fields);
}

void EditGeneric::undoChanges()
{
	if (m_generic) {
		setValues();
	}
}

esdbEntry *EditGeneric::createEntry(int id)
{
	generic *g = new generic(id);
	g->typeId = m_typeDesc->typeId;
	return g;
}

void EditGeneric::setValues()
{
	m_genericNameEdit->setText(m_generic->name);
	m_genericFieldsEditor->loadFields(m_fields);
	m_groupField->setFolder(m_generic->path);
}

void EditGeneric::setup(QString name)
{
	const Theme::Palette &c = Theme::colors();
	setAttribute(Qt::WA_StyledBackground, false);
	QString typeName = m_typeDesc->name;

	QVBoxLayout *outer = new QVBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);
	outer->setSpacing(0);

	m_tile = new IconTile("note");
	QLabel *title = makeLabel(windowTitle(), 20, 700, c.text, false);
	title->setTextFormat(Qt::PlainText);
	QString subtitle = isNew() ?
		QString("A new entry of the type \u201C%1\u201D.").arg(typeName) :
		QString("An entry of the type \u201C%1\u201D.").arg(typeName);
	QWidget *header = makeHeader(m_tile, title, subtitle);
	outer->addWidget(header);

	FormArea *scroll = new FormArea();
	QWidget *form = new QWidget();
	form->setAutoFillBackground(false);
	QGridLayout *g = new QGridLayout(form);
	g->setContentsMargins(Theme::px(24), Theme::px(20), Theme::px(24), Theme::px(22));
	g->setHorizontalSpacing(Theme::px(16));
	g->setVerticalSpacing(Theme::px(16));
	g->setColumnStretch(0, 1);
	g->setColumnStretch(1, 1);

	auto column = [](QLabel *label, QWidget *field) {
		QWidget *w = new QWidget();
		QVBoxLayout *l = new QVBoxLayout(w);
		l->setContentsMargins(0, 0, 0, 0);
		l->setSpacing(Theme::px(7));
		l->addWidget(label);
		l->addWidget(field);
		return w;
	};

	m_genericNameEdit = makeInput("Name");
	m_genericNameEdit->setText(name);
	g->addWidget(column(fieldLabel("Name", m_genericNameEdit), m_genericNameEdit), 0, 0);
	m_groupField = new FolderPicker(m_groupList);
	g->addWidget(column(makeLabel("Folder", 13, 600, c.buttonText, false), m_groupField), 0, 1);

	QList<fieldSpec> requiredGenericFields = m_typeDesc->fields;

	// Every entry has notes, after its type's fields.
	bool hasNotes = false;
	for (auto f : m_typeDesc->fields) {
		if (!f.name.compare(QString("Notes"), Qt::CaseInsensitive)) {
			hasNotes = true;
			break;
		}
	}
	if (!hasNotes) {
		requiredGenericFields.push_back(fieldSpec(QString("Notes"), QString("text block")));
	}

	m_genericFieldsEditor = new GenericFieldsEditor(requiredGenericFields, this);
	g->addWidget(m_genericFieldsEditor, 1, 0, 1, 2);
	g->setRowStretch(2, 1);
	scroll->setWidget(form);
	outer->addWidget(scroll, 1);

	m_settingFields = true;
	m_genericFieldsEditor->loadFields(m_fields);
	m_settingFields = false;

	Footer foot = makeFooter(this, "This entry is too big for the Signet. Shorten or remove something to save it.");
	m_oversized = foot.oversized;
	m_saveButton = foot.save;
	outer->addWidget(foot.widget);
	EditEntryDialog::setupCustom(m_saveButton, m_oversized);

	connect(m_genericNameEdit, SIGNAL(textEdited(QString)), this, SLOT(changed()));
	connect(m_genericNameEdit, SIGNAL(textEdited(QString)), this, SLOT(entryNameEdited()));
	connect(m_groupField, SIGNAL(folderChanged()), this, SLOT(changed()));
	connect(m_genericFieldsEditor, SIGNAL(edited()), this, SLOT(changed()));
	connect(Theme::Notifier::get(), SIGNAL(changed()), this, SLOT(restyle()));

	QWidget::setTabOrder(m_genericNameEdit, m_groupField);
	m_genericFieldsEditor->fixTabOrder(m_groupField);
	restyle();
	updateTile();
	sizeDialog(this, 640, 720, 460);
	m_genericNameEdit->setFocus();
}

void EditGeneric::paintEvent(QPaintEvent *event)
{
	Q_UNUSED(event);
	QPainter p(this);
	p.fillRect(rect(), Theme::colors().panel);
}

void EditGeneric::restyle()
{
	styleInput(m_genericNameEdit);
	update();
}

void EditGeneric::updateTile()
{
	QString name = m_genericNameEdit->text();
	m_tile->set(name, icons().iconFor(name, QString()));
}

void EditGeneric::changed()
{
	if (m_settingFields) {
		return;
	}
	edited();
	updateTile();
	// An entry needs a name.
	if (m_genericNameEdit->text().trimmed().isEmpty()) {
		m_saveButton->setEnabled(false);
	}
}

EditGeneric::~EditGeneric()
{
}

#include "editgenerictype.h"
#include "generic/generictypedesc.h"
#include <QLineEdit>
#include <QBoxLayout>
#include <QLabel>
#include <QPainter>

#include "genericfieldseditor.h"
#include "entryform.h"
#include "pagewidgets.h"
#include "theme.h"
#include "themebutton.h"

using namespace EntryForm;
using namespace PageUi;

extern "C" {
#include "signetdev/host/signetdev.h"
}

QString EditGenericType::entryName()
{
	return m_typeNameEdit->text();
}

esdbEntry *EditGenericType::createEntry(int id)
{
	genericTypeDesc *g = new genericTypeDesc(id);
	return g;
}

void EditGenericType::undoChanges()
{
	if (m_genericTypeDesc) {
		m_typeNameEdit->setText(m_genericTypeDesc->name);
	}
}

void EditGenericType::copyFromGenericFields(genericTypeDesc *g, const genericFields &gf)
{
	g->fields.clear();
	for (int i = 0; i < gf.fieldCount(); i++) {
		genericField f = gf.getField(i);
		fieldSpec fs;
		fs.name = f.name;
		fs.type = f.value;
		g->fields.push_back(fs);
	}
}

void EditGenericType::copyToGenericFields(const genericTypeDesc *g, genericFields &gf)
{
	gf.clear();
	for (auto fs : g->fields) {
		genericField f;
		f.name = fs.name;
		f.type = QString("type desc");
		f.value = fs.type;
		gf.addField(f);
	}
}

void EditGenericType::applyChanges(esdbEntry *ent)
{
	genericTypeDesc *g = static_cast<genericTypeDesc *>(ent);
	g->name = m_typeNameEdit->text();
	g->typeId = m_typeId;
	genericFields gf;
	copyToGenericFields(g, gf);
	m_genericFieldsEditor->saveFields(gf);
	copyFromGenericFields(g, gf);
}

void EditGenericType::setup(QString name)
{
	const Theme::Palette &c = Theme::colors();
	setAttribute(Qt::WA_StyledBackground, false);

	QVBoxLayout *outer = new QVBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);
	outer->setSpacing(0);

	m_tile = new IconTile("types");
	IconTile *tile = m_tile;
	QLabel *title = makeLabel(windowTitle(), 20, 700, c.text, false);
	outer->addWidget(makeHeader(tile, title, "A kind of entry of your own, like a credit card or a license key."));

	FormArea *scroll = new FormArea();
	QWidget *form = new QWidget();
	form->setAutoFillBackground(false);
	QVBoxLayout *fl = new QVBoxLayout(form);
	fl->setContentsMargins(Theme::px(24), Theme::px(20), Theme::px(24), Theme::px(22));
	fl->setSpacing(Theme::px(7));

	m_typeNameEdit = makeInput("Type name");
	m_typeNameEdit->setText(name);
	m_typeNameEdit->setPlaceholderText("Like Credit card");
	fl->addWidget(fieldLabel("Type name", m_typeNameEdit));
	fl->addWidget(m_typeNameEdit);
	fl->addSpacing(Theme::px(16));
	m_genericFieldsEditor = new GenericFieldsEditor(QList<fieldSpec>(), this, true);
	fl->addWidget(m_genericFieldsEditor);
	fl->addStretch(1);
	scroll->setWidget(form);
	outer->addWidget(scroll, 1);

	Footer foot = makeFooter(this, "This entry type is too big for the Signet. Remove a field to save it.");
	m_oversized = foot.oversized;
	m_saveButton = foot.save;
	outer->addWidget(foot.widget);
	EditEntryDialog::setupCustom(m_saveButton, m_oversized);

	connect(m_genericFieldsEditor, SIGNAL(edited()), this, SLOT(changed()));
	connect(m_typeNameEdit, SIGNAL(textEdited(QString)), this, SLOT(changed()));
	connect(m_typeNameEdit, SIGNAL(textEdited(QString)), this, SLOT(entryNameEdited()));
	connect(Theme::Notifier::get(), SIGNAL(changed()), this, SLOT(restyle()));

	connect(m_typeNameEdit, &QLineEdit::textEdited, this, [this]() { updateTile(); });

	m_genericFieldsEditor->fixTabOrder(m_typeNameEdit);
	restyle();
	updateTile();
	sizeDialog(this, 600, 620, 420);
	m_typeNameEdit->setFocus();
}

void EditGenericType::paintEvent(QPaintEvent *event)
{
	Q_UNUSED(event);
	QPainter p(this);
	p.fillRect(rect(), Theme::colors().panel);
}

void EditGenericType::restyle()
{
	styleInput(m_typeNameEdit);
	update();
}

void EditGenericType::updateTile()
{
	// The list shows a type by its first letter.
	m_tile->set(m_typeNameEdit->text().trimmed(), QIcon());
}

void EditGenericType::changed()
{
	if (m_settingFields) {
		return;
	}
	edited();
	// A type needs a name.
	if (m_typeNameEdit->text().trimmed().isEmpty()) {
		m_saveButton->setEnabled(false);
	}
}

EditGenericType::EditGenericType(int id, u16 typeId, const QString &name, QWidget *parent) :
	EditEntryDialog(QString("Entry type"), id, parent),
	m_genericTypeDesc(nullptr),
	m_genericFieldsEditor(nullptr),
	m_typeId(typeId)

{
	setup(name);
}

EditGenericType::EditGenericType(genericTypeDesc *g, QWidget *parent) :
	EditEntryDialog(QString("Entry type"), g, parent),
	m_genericTypeDesc(nullptr),
	m_genericFieldsEditor(nullptr),
	m_typeId(g->typeId)
{
	setup(g->name);
	genericFields gf;
	copyToGenericFields(g, gf);
	m_settingFields = true;
	m_genericFieldsEditor->loadFields(gf);
	m_settingFields = false;
}

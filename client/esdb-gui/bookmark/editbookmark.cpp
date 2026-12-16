#include "editbookmark.h"

#include "bookmark.h"
#include "entryform.h"
#include "entryiconprovider.h"
#include "pagewidgets.h"
#include "theme.h"
#include "themebutton.h"

#include <QBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>

using namespace EntryForm;
using namespace PageUi;

EditBookmark::EditBookmark(int id, const QString &name, QWidget *parent) :
	EditEntryDialog("Bookmark", id, parent),
	m_bookmark(nullptr)
{
	setup(name);
}

EditBookmark::EditBookmark(bookmark *bookmark, QWidget *parent) :
	EditEntryDialog("Bookmark", bookmark, parent),
	m_bookmark(bookmark)
{
	setup(bookmark->name);
	m_settingFields = true;
	m_urlField->setText(bookmark->url);
	m_settingFields = false;
	updateTile();
}

void EditBookmark::setup(QString name)
{
	const Theme::Palette &c = Theme::colors();
	setWindowTitle(isNew() ? "New bookmark" : "Edit bookmark");
	setAttribute(Qt::WA_StyledBackground, false);

	QVBoxLayout *outer = new QVBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);
	outer->setSpacing(0);

	m_tile = new IconTile("bookmark");
	m_title = makeLabel(isNew() ? "New bookmark" : "Edit bookmark", 20, 700, c.text, false);
	outer->addWidget(makeHeader(m_tile, m_title, "The icon comes from your icon pack and follows the website."));

	FormArea *scroll = new FormArea();
	QWidget *form = new QWidget();
	form->setAutoFillBackground(false);
	QVBoxLayout *fl = new QVBoxLayout(form);
	fl->setContentsMargins(Theme::px(24), Theme::px(20), Theme::px(24), Theme::px(22));
	fl->setSpacing(Theme::px(7));

	m_nameField = makeInput("Name");
	m_nameField->setText(name);
	fl->addWidget(fieldLabel("Name", m_nameField));
	fl->addWidget(m_nameField);
	fl->addSpacing(Theme::px(9));
	m_urlField = makeInput("Website");
	m_urlField->setPlaceholderText("https://");
	fl->addWidget(fieldLabel("Website", m_urlField));
	fl->addWidget(m_urlField);
	fl->addStretch(1);
	scroll->setWidget(form);
	outer->addWidget(scroll, 1);

	Footer foot = makeFooter(this, "This bookmark is too big for the Signet. Shorten it to save it.");
	m_oversized = foot.oversized;
	m_saveButton = foot.save;
	outer->addWidget(foot.widget);
	EditEntryDialog::setupCustom(m_saveButton, m_oversized);

	connect(m_nameField, SIGNAL(textEdited(QString)), this, SLOT(changed()));
	connect(m_nameField, SIGNAL(textEdited(QString)), this, SLOT(entryNameEdited()));
	connect(m_urlField, SIGNAL(textEdited(QString)), this, SLOT(changed()));
	connect(Theme::Notifier::get(), SIGNAL(changed()), this, SLOT(restyle()));

	restyle();
	updateTile();
	sizeDialog(this, 560, 430, 400);
	m_nameField->setFocus();
}

void EditBookmark::paintEvent(QPaintEvent *event)
{
	Q_UNUSED(event);
	QPainter p(this);
	p.fillRect(rect(), Theme::colors().panel);
}

void EditBookmark::restyle()
{
	styleInput(m_nameField);
	styleInput(m_urlField);
	update();
}

void EditBookmark::updateTile()
{
	QString name = m_nameField->text();
	m_tile->set(name, icons().iconFor(name, m_urlField->text()));
}

void EditBookmark::changed()
{
	edited();
	updateTile();
	// A bookmark needs a name.
	if (m_nameField->text().trimmed().isEmpty()) {
		m_saveButton->setEnabled(false);
	}
}

QString EditBookmark::entryName()
{
	return m_nameField->text();
}

void EditBookmark::applyChanges(esdbEntry *e)
{
	bookmark *b = static_cast<bookmark *>(e);
	b->name = entryName();
	b->url = m_urlField->text();
}

void EditBookmark::undoChanges()
{
	if (m_bookmark) {
		m_nameField->setText(m_bookmark->name);
		m_urlField->setText(m_bookmark->url);
	}
}

esdbEntry *EditBookmark::createEntry(int id)
{
	return new bookmark(id);
}

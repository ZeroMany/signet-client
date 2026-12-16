#ifndef NEWBOOKMARK_H
#define NEWBOOKMARK_H

#include "editentrydialog.h"

class QLabel;
class QLineEdit;
class ThemeButton;

struct esdbEntry;
struct bookmark;

namespace EntryForm {
class IconTile;
}

//
// New bookmark and Edit bookmark, in the look of the Edit account
// window: a name and a website. Save writes it to the Signet (one press
// of its button) and closes the window.
//
class EditBookmark : public EditEntryDialog
{
	Q_OBJECT
	QLineEdit *m_nameField;
	QLineEdit *m_urlField;
	EntryForm::IconTile *m_tile;
	QLabel *m_title;
	ThemeButton *m_saveButton;
	QLabel *m_oversized;
	bookmark *m_bookmark;
	void setup(QString name);
	QString entryName();
	void applyChanges(esdbEntry *e);
	void undoChanges();
	esdbEntry *createEntry(int id);
	void updateTile();
protected:
	void paintEvent(QPaintEvent *event) override;
private slots:
	void changed();
	void restyle();
public:
	EditBookmark(bookmark *bookmark, QWidget *parent = 0);
	EditBookmark(int id, const QString &name, QWidget *parent = 0);
};

#endif // NEWBOOKMARK_H

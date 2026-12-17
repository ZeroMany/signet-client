#ifndef ENTRYNAMEDIALOG_H
#define ENTRYNAMEDIALOG_H

#include "paneldialog.h"

class QLabel;
class QLineEdit;

//
// Asks for another name for an imported entry when one with its name is
// already on the Signet.
//
class EntryRenameDialog : public PanelDialog
{
	Q_OBJECT

	bool m_okayPressed;
	QLabel *m_warningLabel;
	QLineEdit *m_newNameEdit;
public:
	EntryRenameDialog(QString initialName, QWidget *parent = 0);
	QString newName();
	bool isOkayPressed()
	{
		return m_okayPressed;
	}
public slots:
	void okayPressed();
	void cancelPressed();
	void textEdited(QString);
};

#endif // ENTRYNAMEDIALOG_H

#ifndef KEEPASSUNLOCKDIALOG_H
#define KEEPASSUNLOCKDIALOG_H

#include <QDialog>

#include "paneldialog.h"

class Database;
class QLineEdit;
class QLabel;
class QFile;

//
// Opening a KeePass file to import it: its password, its key file, or
// both.
//
class KeePassUnlockDialog : public PanelDialog
{
	Q_OBJECT
	Database *m_keePassDatabase;
	QLineEdit *m_passwordEdit;
	QLineEdit *m_keyPathEdit;
	ThemeButton *m_keyPathBrowse;
	QLabel *m_warnLabel;
	QFile *m_databaseFile;
public:
	KeePassUnlockDialog(QFile *file, QWidget *parent);
	Database *database()
	{
		return m_keePassDatabase;
	}
public slots:
	void okayPressed();
	void cancelPressed();
	void keyPathBrowse();
	void passwordTextEdited();
	void keyFileTextEdited();
};

#endif // KEEPASSUNLOCKDIALOG_H

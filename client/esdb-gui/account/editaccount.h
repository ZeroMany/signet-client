#ifndef EDITACCOUNT_H
#define EDITACCOUNT_H

#include <QDialog>
#include "signetapplication.h"
#include "editentrydialog.h"
#include "genericfields.h"

class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QSpinBox;
class QVBoxLayout;
class LinkButton;
class ThemeButton;
struct account;
struct block;
struct signetdevCmdRespInfo;

namespace PageUi {
class ToggleSwitch;
}
namespace EntryForm {
class IconTile;
}
namespace EditAccountUi {
class FolderPicker;
class PasswordBox;
class StrengthMeter;
class ExtraFieldRow;
}

//
// New account and Edit account, as in the design's Edit account window:
// name and folder, username and email, the password with its strength and
// the generator, the website, notes and extra fields. Save writes the
// entry to the Signet (one press of its button) and closes the window.
//
class EditAccount : public EditEntryDialog
{
	Q_OBJECT
public:
	EditAccount(int id, QString entryName, QStringList groupList, QWidget *parent = 0);
	EditAccount(account *generic, QStringList groupList, QWidget *parent = 0);
	virtual ~EditAccount();
public slots:
	void browseUrl();
	void accountNameEdited();
protected:
	void paintEvent(QPaintEvent *event) override;
private slots:
	void usernameEditingFinished();
	void changed();
	void generate();
	void generatorOptionsChanged();
	void toggleGeneratorOptions();
	void signetdevGetRandBits(signetdevCmdRespInfo info, QByteArray block);
	void updateStrength();
	void addExtraField();
	void removeExtraField(EditAccountUi::ExtraFieldRow *row);
	void restyle();
private:
	account *m_acct;
	QStringList m_groupList;
	// Copies of the hidden values taken when the window opens, so they're
	// still here after the app wipes them from the entry in memory.
	QString m_savedPassword;
	genericFields m_savedFields;

	EntryForm::IconTile *m_tile;
	QLabel *m_title;
	QLineEdit *m_accountNameEdit;
	EditAccountUi::FolderPicker *m_folder;
	QLineEdit *m_usernameEdit;
	QLineEdit *m_emailEdit;
	EditAccountUi::PasswordBox *m_password;
	EditAccountUi::StrengthMeter *m_meter;
	QLabel *m_strengthLabel;
	QLabel *m_strengthDetail;
	LinkButton *m_optionsLink;
	QWidget *m_options;
	QSpinBox *m_length;
	PageUi::ToggleSwitch *m_symbols;
	QLineEdit *m_symbolSet;
	QLineEdit *m_urlEdit;
	QPlainTextEdit *m_notesEdit;
	QVBoxLayout *m_extraLayout;
	QList<EditAccountUi::ExtraFieldRow *> m_extraRows;
	ThemeButton *m_saveButton;
	QLabel *m_oversized;
	QList<QWidget *> m_inputs;

	int m_randToken;
	QString m_generated;  // the last generated password, while it's unchanged

	void setup(QString name);
	void setAccountValues();
	EditAccountUi::ExtraFieldRow *addExtraRow(const QString &name, const QString &type, const QString &value);
	void updateTile();
	void updateSaveButton();
	virtual QString entryName() override;
	virtual void applyChanges(esdbEntry *) override;
	virtual esdbEntry *createEntry(int id) override;
	virtual void undoChanges() override;
};

#endif // EDITACCOUNT_H

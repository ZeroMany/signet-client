#ifndef CLEARTEXTPASSWORDSELECTOR_H
#define CLEARTEXTPASSWORDSELECTOR_H

#include <QObject>
#include <QWidget>
#include <QDialog>
#include <QStringList>
#include <QList>

class QLabel;
struct cleartext_pass;
struct signetdevCmdRespInfo;

#include "paneldialog.h"
#include "signetapplication.h"

extern "C" {
#include "signetdev/host/signetdev.h"
}

#include <QVector>

class ButtonWaitDialog;

//
// Password slots: the Signet's four slots, each with its name and Edit
// (or Set up for an empty one) and Clear.
//
class cleartextPasswordSelector : public PanelDialog
{
	Q_OBJECT
	struct SlotRow {
		QLabel *name;
		ThemeButton *open;
		ThemeButton *clear;
	};
	QList<SlotRow> m_rows;
	QVector<int> m_formats;
	QStringList m_names;
	int m_signetdevCmdToken;
	int m_index;
	ButtonWaitDialog *m_buttonWaitDialog;
	void updateRow(int index);
	void setBusy(bool busy);
public:
	cleartextPasswordSelector(QVector<int> formats, QStringList names, QWidget *parent = NULL);
private slots:
	void openPressed(int index);
	void deletePressed(int index);
	void signetdevReadCleartextPassword(struct signetdevCmdRespInfo, cleartext_pass);
	void signetdevCmdResp(signetdevCmdRespInfo);
	void buttonWaitFinished(int);
};

#endif // CLEARTEXTPASSWORDSELECTOR_H

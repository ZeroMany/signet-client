#ifndef BUTTONWAITDIALOG_H
#define BUTTONWAITDIALOG_H

#include <QDialog>
// Callers compare the result with QMessageBox::Ok and QMessageBox::Cancel.
#include <QMessageBox>

class QString;
class ButtonWaitWidget;

//
// A small window that asks you to press (or hold) the button on your
// Signet, for the windows that open over the main one (editing an
// entry, changing the master password, the YubiKey and password slot
// windows). It shows the same card as the main window, with the seconds
// left and Cancel (Esc).
//
// It finishes with QMessageBox::Ok when the caller calls done() after
// the Signet answers, and with QMessageBox::Cancel when you cancel or
// the time runs out.
//
class ButtonWaitDialog : public QDialog
{
	Q_OBJECT
	ButtonWaitWidget *m_card;
protected:
	void paintEvent(QPaintEvent *event) override;
public:
	// action says what the press is for, like "save the changes to
	// "GitHub"".
	ButtonWaitDialog(QString title, QString action, QWidget *parent = nullptr, bool longPress = false);
	void resetTimeout();
public slots:
	void signetdevTimerEvent(int);
private slots:
	void cancelWait();
};

#endif // BUTTONWAITDIALOG_H

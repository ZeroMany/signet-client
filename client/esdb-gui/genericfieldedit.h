#ifndef GENERICFIELDEDIT_H
#define GENERICFIELDEDIT_H

#include "signetapplication.h"

#include <QString>
#include <QObject>
#include <QVector>

class QAction;
class QBoxLayout;

class QWidget;
class ButtonWaitDialog;
class ThemeButton;

class genericFieldEdit : public QObject
{
	Q_OBJECT
	QString m_name;
	QWidget *m_parent;
	QWidget *m_widget;
	ThemeButton *m_copyButton;
	ThemeButton *m_typeButton;
	ThemeButton *m_deleteButton;
	QWidget *m_editWidget;
	ButtonWaitDialog *m_buttonWait;
	QVector<u16> m_keysToType;
	QAction *m_showAction;
	bool m_secretField;
	bool m_shown;
	void addButtons(QBoxLayout *layout, bool canRemove, bool outputEnable, Qt::Alignment align);
	void setShown(bool shown);
protected:
	bool m_enableHideCheckbox;
	// The field: its name above its box, and Copy, Type and Remove
	// beside it. A secret field has Show in its box. Without output (an entry type's field), the
	// name and the box share one line.
	void createWidget(bool canRemove, QWidget *editWidget, bool outputEnable = true);
	// The same for a box a few lines tall.
	void createTallWidget(int rows, bool canRemove, QWidget *editWidget);
	// Restyles the box for the theme.
	virtual void restyle();
	virtual void showContent()
	{

	}
	virtual void hideContent()
	{

	}
public:
	genericFieldEdit(const QString &name, bool secretField, QWidget *parent);

	virtual QString toString() const = 0;

	virtual QString type() = 0;

	QString name() const
	{
		return m_name;
	}

	QString displayName() const
	{
		if (m_name.size() > 0 && m_name[0] == '.') {
			QString nameCpy = m_name;
			return nameCpy.remove(0,1);
		} else {
			return m_name;
		}
	}

	virtual void fromString(const QString &s) = 0;

	bool isSecretField() const;

	QWidget *widget() const
	{
		return m_widget;
	}

	QWidget *editWidget() const
	{
		return m_editWidget;
	}

	virtual void setFocus()
	{
		m_editWidget->setFocus();
	}

	virtual ~genericFieldEdit()
	{
	}

	int m_signetdevCmdToken;

public slots:
	void deletePressed();
	void typePressed();
	void copyPressed();
	void typeFieldFinished(int);
	void signetdevCmdResp(signetdevCmdRespInfo info);
	void toggleShown();
signals:
	void edited();
	void editingFinished();
	void remove(QString);
private slots:
	void retryTypeData();
};

#endif // GENERICFIELDEDIT_H

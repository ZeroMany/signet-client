#ifndef SEARCHFIELD_H
#define SEARCHFIELD_H

#include <QWidget>

class QLineEdit;

//
// The search box above the list, with a search icon and the key that
// gets you there (Ctrl F).
//
class SearchField : public QWidget
{
	Q_OBJECT
public:
	explicit SearchField(QWidget *parent = nullptr);
	QLineEdit *lineEdit() const
	{
		return m_edit;
	}
	void setPlaceholder(const QString &text);
private slots:
	// After the accent color or the look changes in Settings.
	void updateAccent();
public:
	QSize sizeHint() const override;
protected:
	void paintEvent(QPaintEvent *event) override;
	void mousePressEvent(QMouseEvent *event) override;
	bool eventFilter(QObject *watched, QEvent *event) override;
private:
	QLineEdit *m_edit;
	QString m_hint;
};

#endif // SEARCHFIELD_H

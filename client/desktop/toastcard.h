#ifndef TOASTCARD_H
#define TOASTCARD_H

#include <QList>
#include <QPair>
#include <QString>
#include <QTimer>
#include <QWidget>

class ThemeButton;

//
// The note at the bottom of the main area that says what just happened,
// like "Password copied" or "Typed your GitHub login".
//
class ToastCard : public QWidget
{
	Q_OBJECT
public:
	enum Icon {
		Check,
		Typed,
		Opened
	};
	explicit ToastCard(QWidget *parent = nullptr);
	// hideAfterMs 0 keeps the note until it is dismissed or replaced.
	void showNote(Icon icon, const QString &title, const QString &text, bool canClear, int hideAfterMs);
	void setText(const QString &text);
	QSize sizeHint() const override;
	QSize minimumSizeHint() const override;
public slots:
	void dismiss();
signals:
	void clearNow();
	void dismissed();
protected:
	void paintEvent(QPaintEvent *event) override;
	void resizeEvent(QResizeEvent *event) override;
private:
	ThemeButton *m_clearButton;
	ThemeButton *m_closeButton;
	QTimer m_hideTimer;
	Icon m_icon;
	QString m_title;
	QString m_text;
	void placeButtons();
};

//
// The row of keyboard shortcuts at the bottom of the main area.
//
class ShortcutBar : public QWidget
{
	Q_OBJECT
public:
	explicit ShortcutBar(QWidget *parent = nullptr);
	// Each item is a key name ("Ctrl C") and what it does.
	void setItems(const QList<QPair<QString, QString> > &items);
	QSize sizeHint() const override;
	QSize minimumSizeHint() const override;
protected:
	void paintEvent(QPaintEvent *event) override;
private:
	QList<QPair<QString, QString> > m_items;
	int itemWidth(const QPair<QString, QString> &item) const;
};

#endif // TOASTCARD_H

#ifndef PAGEWIDGETS_H
#define PAGEWIDGETS_H

#include <QAbstractButton>
#include <QColor>
#include <QList>
#include <QStringList>
#include <QWidget>

#include "themebutton.h"

class QBoxLayout;
class QLabel;

//
// Pieces shared by the app's full pages (Device and backups, Settings):
// the big rounded panels and their rows, layouts that put things side by
// side when there is room, and the switches and choices of Settings.
//
namespace PageUi {

QLabel *makeLabel(const QString &text, qreal size, int weight, const QColor &color, bool wrap = true);
QLabel *iconLabel(const QString &icon, const QColor &color, int size);
// A panel's heading, 16 px bold.
QLabel *sectionTitle(const QString &text, const QColor &color);
// A small rounded label like "On - slot 1".
void styleBadge(QLabel *badge, const QColor &color);
// The 36 px buttons on the right of a row.
ThemeButton *rowButton(const QString &text, ThemeButton::Kind kind = ThemeButton::Outline);
// A text box or number box in the look of the pages.
void styleField(QWidget *field);

// The big rounded cards of a page.
class Panel : public QWidget
{
public:
	explicit Panel(bool danger = false, QWidget *parent = nullptr);
protected:
	void paintEvent(QPaintEvent *event) override;
private:
	bool m_danger;
};

// A row of a panel, with a thin line under it (or above it).
class SettingRow : public QWidget
{
public:
	explicit SettingRow(bool divider, bool above = false, QWidget *parent = nullptr);
	void setDivider(bool divider);
protected:
	void paintEvent(QPaintEvent *event) override;
private:
	bool m_divider;
	bool m_above;
};

// Widgets side by side when there is room for each to be at least
// minColumn wide, else one above the other.
class ResponsiveRow : public QWidget
{
public:
	ResponsiveRow(int minColumn, int gap, int rowGap, QWidget *parent = nullptr);
	void addWidget(QWidget *w);
protected:
	void resizeEvent(QResizeEvent *event) override;
private:
	QBoxLayout *m_layout;
	QList<QWidget *> m_widgets;
	int m_minColumn;
	int m_gap;
	int m_rowGap;
};

// A title on the left and buttons on the right, or the buttons under the
// title when the left part would be narrower than minLeft.
class WrapRow : public QWidget
{
public:
	WrapRow(QWidget *left, QWidget *right, int minLeft, QWidget *parent = nullptr);
protected:
	void resizeEvent(QResizeEvent *event) override;
private:
	QBoxLayout *m_layout;
	QWidget *m_right;
	int m_minLeft;
};

// An on and off switch: the accent color with the knob on the right when
// it is on.
class ToggleSwitch : public QAbstractButton
{
public:
	explicit ToggleSwitch(const QString &accessibleName, QWidget *parent = nullptr);
	QSize sizeHint() const override;
protected:
	void paintEvent(QPaintEvent *event) override;
	void enterEvent(QEnterEvent *event) override;
	void leaveEvent(QEvent *event) override;
private:
	bool m_hover;
};

// Two or three choices side by side, one of them on (List spacing:
// Comfortable or Compact).
class Segmented : public QWidget
{
	Q_OBJECT
public:
	Segmented(const QStringList &labels, const QString &accessibleName, QWidget *parent = nullptr);
	int current() const
	{
		return m_current;
	}
	void setCurrent(int index);
	QSize sizeHint() const override;
	QSize minimumSizeHint() const override;
signals:
	void currentChanged(int index);
protected:
	void paintEvent(QPaintEvent *event) override;
	void mousePressEvent(QMouseEvent *event) override;
	void mouseMoveEvent(QMouseEvent *event) override;
	void leaveEvent(QEvent *event) override;
	void keyPressEvent(QKeyEvent *event) override;
	void focusInEvent(QFocusEvent *event) override;
	void focusOutEvent(QFocusEvent *event) override;
private:
	QList<QRect> segmentRects() const;
	int segmentAt(const QPoint &pos) const;
	void updateAccessibleName();
	QStringList m_labels;
	QString m_name;
	int m_current;
	int m_hover;
};

}

#endif // PAGEWIDGETS_H

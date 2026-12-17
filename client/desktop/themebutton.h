#ifndef THEMEBUTTON_H
#define THEMEBUTTON_H

#include <QAbstractButton>
#include <QString>

//
// A button in the new look: an optional line icon, a label and an
// optional key hint (like "Esc") on the right.
//
class ThemeButton : public QAbstractButton
{
	Q_OBJECT
public:
	enum Kind {
		Primary,  // filled with the accent color
		Outline,  // a thin border
		Soft,     // a gray fill and a thin border
		Plain,    // no border until the mouse is over it
		Danger,   // a red outline and red text: Reset..., Wipe...
		DangerPrimary // filled red: "Wipe the Signet"
	};
	ThemeButton(const QString &text, Kind kind = Outline, QWidget *parent = nullptr);
	void setIconName(const QString &name)
	{
		m_iconName = name;
		updateGeometry();
		update();
	}
	// A small icon after the label, like the arrow of a menu button.
	void setTrailingIcon(const QString &name)
	{
		m_trailingIcon = name;
		updateGeometry();
		update();
	}
	void setHint(const QString &hint)
	{
		m_hint = hint;
		updateGeometry();
		update();
	}
	void setKind(Kind kind)
	{
		m_kind = kind;
		update();
	}
	// Sizes are in design pixels (see Theme::px).
	void setMetrics(int height, int radius, int fontPx, int padding)
	{
		m_height = height;
		m_radius = radius;
		m_fontPx = fontPx;
		m_padding = padding;
		updateGeometry();
		update();
	}
	// Left-aligned contents that fill the button's width (sidebar buttons).
	void setStretchContents(bool stretch)
	{
		m_stretch = stretch;
		update();
	}
	QSize sizeHint() const override;
	QSize minimumSizeHint() const override;
protected:
	void paintEvent(QPaintEvent *event) override;
	void enterEvent(QEnterEvent *event) override;
	void leaveEvent(QEvent *event) override;
private:
	QString m_iconName;
	QString m_trailingIcon;
	QString m_hint;
	Kind m_kind;
	int m_height;
	int m_radius;
	int m_fontPx;
	int m_padding;
	bool m_stretch;
	bool m_hover;
};

#endif // THEMEBUTTON_H

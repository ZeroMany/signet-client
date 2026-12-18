#ifndef PANELDIALOG_H
#define PANELDIALOG_H

#include <QDialog>
#include <QString>

#include "themebutton.h"

class QLabel;
class QLineEdit;
class QProgressBar;
class QVBoxLayout;
namespace PageUi {
class ToggleSwitch;
}

namespace EntryForm {
class ChoiceBox;
class IconTile;
}

//
// The frame the smaller windows share (Change master password, the
// password slots, the YubiKey windows, Reset, the importers, About), in
// the look of the entry editors: an icon, a title and a line under it at
// the top, the content, and a row of buttons at the bottom, all on the
// panel color.
//
class PanelDialog : public QDialog
{
	Q_OBJECT
public:
	PanelDialog(const QString &title, const QString &icon, const QString &subtitle, QWidget *parent = nullptr);

	// Where the content goes. It scrolls when the window is short.
	QVBoxLayout *body() const
	{
		return m_body;
	}
	// The buttons at the bottom: Cancel (or Close) and the main one.
	ThemeButton *cancelButton() const
	{
		return m_cancel;
	}
	ThemeButton *primaryButton() const
	{
		return m_primary;
	}
	// The main button's text and kind. With no text, there's none.
	void setPrimary(const QString &text, ThemeButton::Kind kind = ThemeButton::Primary);
	// A line beside the buttons, like "You'll press the Signet's button
	// once to confirm."
	void setFooterNote(const QString &text, const QString &icon = QString("device"));
	// One more button at the bottom, between Cancel and the main one,
	// like Skip.
	ThemeButton *addFooterButton(const QString &text, ThemeButton::Kind kind = ThemeButton::Outline);
	void setTitle(const QString &title);
	void setSubtitle(const QString &subtitle);
	// The design's width, and as tall as the screen allows.
	void finish(int width, int height, int minHeight);

	// Parts for the content.
	QLabel *addLabel(const QString &text);      // a field's name
	QLabel *addText(const QString &text);       // a soft paragraph
	QLabel *addError();                         // red, hidden until set
	QLineEdit *addInput(const QString &label, bool secret = false);
	// A thin bar in the accent color, with its name above it.
	QProgressBar *addProgress(const QString &label, QLabel **labelOut = nullptr);
	// A switch with its text beside it.
	PageUi::ToggleSwitch *addToggle(const QString &text);
	void addSpacing(int px);
	// A part with a heading, that can be shown and hidden as one. Until
	// endSection(), the parts above go into it.
	QWidget *beginSection(const QString &title);
	void endSection();
	// Sends the parts into a layout of the caller's, like a page of a
	// QStackedWidget in the body, until endSection().
	void beginParts(QVBoxLayout *layout);
	// Restyles the text boxes for the theme.
	void styleInputs();

	// "Unlock time": how hard the keys are to work out, 4 to 8 (6 is
	// recommended), with the line that explains it under it. The data
	// is the level, "4" to "8". It starts at 6, or at currentLevel (the
	// Signet's level now) when that is higher.
	EntryForm::ChoiceBox *addUnlockTime(QLabel **help = nullptr, int currentLevel = 0);

	// A strength meter for a new master password: a bar and a line
	// saying "Too weak", "Fair", "Good" or "Strong" with advice, kept up
	// to date as `edit` changes. Hidden while the box is empty.
	QWidget *addStrengthMeter(QLineEdit *edit);
	// True if the password may be used as a master password. If not,
	// shows why in `error`.
	static bool checkPasswordStrength(const QString &password, QLabel *error);

	// Shows the error under a field, or hides it with empty text.
	static void setError(QLabel *error, const QString &text);
protected:
	void paintEvent(QPaintEvent *event) override;
private slots:
	void restyle();
private:
	EntryForm::IconTile *m_tile;
	QLabel *m_title;
	QLabel *m_subtitle;
	QVBoxLayout *m_body;
	QVBoxLayout *m_target; // where the parts go: the body or a section
	QLabel *m_footerIcon;
	QLabel *m_footerNote;
	ThemeButton *m_cancel;
	ThemeButton *m_primary;
	QList<QLineEdit *> m_inputs;
	QList<QProgressBar *> m_bars;
	QList<QProgressBar *> m_meters; // strength bars, colored by rating
	void styleBars();
};

namespace EntryForm {
// Adds Show and Hide inside a password box.
void addShowToggle(QLineEdit *edit, const QString &what);
}

#endif // PANELDIALOG_H

#ifndef STRENGTHINDICATOR_H
#define STRENGTHINDICATOR_H

// How strong a password is, shown under it: a bar in four parts, the
// rating with "about N bits" and the number of characters, then a chip for
// each kind of character (abc, ABC, 123, #$&) with how many there are.
// A kind that's missing is dimmed, never shown as an error.
//
// The rating is HwKey::ratePassword, the same for a master password and a
// saved password. Below 40 bits a master password is "Too weak" and
// refused; a saved password reads "Weak" and can still be saved.
//
// It keeps only the numbers it shows, never the password.

#include <QWidget>
#include <QVector>

#include "hwkey/passwordstrength.h"

class QPainter;

namespace Strength {

// Everything the indicator shows about one password.
struct Summary {
	bool empty = true;
	double bits = 0;
	HwKey::PasswordRating rating = HwKey::PASSWORD_TOO_WEAK;
	QString label;  // "No password yet", "Too weak" or "Weak", "Fair", "Good", "Strong"
	QString advice; // for a master password, how to make it stronger
	HwKey::CharacterCounts counts;
};

// master: a master password, which says "Too weak" rather than "Weak".
Summary summarize(const QString &password, bool master);

// The color of the rating, the bar and the label.
QColor ratingColor(const Summary &s);
// "about 62 bits", or empty.
QString bitsText(const Summary &s);
// "14 characters", or empty.
QString lengthText(const Summary &s);
// The whole thing in words, for screen readers.
QString spokenText(const Summary &s);

// The color of a character in a shown password, matching its chip.
QColor characterColor(QChar c);
QFont passwordFont(qreal designPx);
// A password with each character in its kind's color, cut short with
// "…" if it doesn't fit. Returns the width it used.
int paintPassword(QPainter &p, const QRect &r, const QString &password, const QFont &font);

// Sizes, in pixels on this screen.
int barHeight();
int lineHeight();  // the rating line
int chipHeight();
int gap();         // between the parts

// The four-part bar.
void paintBar(QPainter &p, const QRectF &r, const Summary &s);
// The rating line: label, bits, and (if rightAlignLength) the length at
// the right end, else just after the bits. Returns the width it used.
int paintRating(QPainter &p, const QRect &r, const Summary &s, bool rightAlignLength = true);
// Where each of the four chips goes, from the top left, wrapping at
// `width`. Returns the rows' total height.
int layoutChips(int width, const Summary &s, QVector<QRect> *rects);
void paintChips(QPainter &p, const QPoint &origin, const QVector<QRect> &rects, const Summary &s);
// "Uppercase: 3", for a chip's tooltip.
QString chipTip(int type, const Summary &s);

} // namespace Strength

class StrengthIndicator : public QWidget
{
	Q_OBJECT
public:
	enum Kind {
		MasterPassword, // "Too weak", with advice under the chips
		SavedPassword   // "Weak", no advice
	};
	explicit StrengthIndicator(Kind kind, QWidget *parent = nullptr);

	// Rates the password. It isn't kept.
	void setPassword(const QString &password);
	const Strength::Summary &summary() const
	{
		return m_summary;
	}
	// A widget at the right end of the chips' row, like a link.
	void setCornerWidget(QWidget *widget);

	bool hasHeightForWidth() const override;
	int heightForWidth(int width) const override;
	QSize sizeHint() const override;
	QSize minimumSizeHint() const override;

protected:
	void paintEvent(QPaintEvent *event) override;
	void resizeEvent(QResizeEvent *event) override;
	bool event(QEvent *event) override;

private:
	Kind m_kind;
	Strength::Summary m_summary;
	QWidget *m_corner;
	int chipsWidth(int width) const;
	int adviceHeight(int width) const;
	int chipsTop() const;
	void placeCorner();
};

#endif

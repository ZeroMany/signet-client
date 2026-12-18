#ifndef HWKEY_PASSWORDSTRENGTH_H
#define HWKEY_PASSWORDSTRENGTH_H

// A rough check of how hard a master password is to guess, for the
// strength meter under "New master password".
//
// It estimates how many guesses a password-cracking program would need,
// as a number of bits (each bit doubles the guesses). It looks for what
// those programs try first: common passwords and words, names, years,
// dates, repeats, sequences like "abcd" or "1234", keyboard rows like
// "qwerty", and letters swapped for look-alikes ("p@ssw0rd"). Whatever
// doesn't match one of those counts as random characters.
//
// It is deliberately cautious: it can rate a strong password lower than
// it deserves, but it should not rate a weak one as strong. It never
// stores or sends the password anywhere.

#include <QString>

namespace HwKey {

enum PasswordRating {
	PASSWORD_TOO_WEAK = 0, // refused as a master password
	PASSWORD_FAIR = 1,
	PASSWORD_GOOD = 2,
	PASSWORD_STRONG = 3
};

enum {
	// Fewer estimated bits than this is refused. 2^40 guesses take one
	// gaming graphics card decades at unlock time 6, and still months
	// for a hundred of them. A person-made password like "Summer2024!"
	// is around 25.
	MIN_PASSWORD_BITS = 40,
	GOOD_PASSWORD_BITS = 55,
	STRONG_PASSWORD_BITS = 70
};

struct PasswordStrength {
	double bits = 0;  // estimated guesses, as a power of 2
	PasswordRating rating = PASSWORD_TOO_WEAK;
	QString label;    // "Too weak", "Fair", "Good" or "Strong"
	QString advice;   // one sentence on how to make it stronger, or empty
	bool acceptable() const { return rating != PASSWORD_TOO_WEAK; }
};

PasswordStrength ratePassword(const QString &password);

} // namespace HwKey

#endif

#include "passwordstrength.h"

#include <QSet>
#include <QStringList>
#include <QVector>
#include <cmath>

namespace HwKey {

namespace {

// Passwords and words that cracking programs try first. Matched against
// each run of letters, ignoring case and look-alike swaps. It is short on
// purpose: anything that looks like an ordinary word is already counted as
// cheap (see wordBits), this list only catches the very first guesses.
const char *const COMMON[] = {
	"password", "passwort", "passe", "secret", "letmein", "welcome", "admin", "administrator",
	"login", "user", "guest", "test", "default", "changeme", "access", "master", "root",
	"qwerty", "qwertz", "azerty", "asdf", "zxcv", "qazwsx", "iloveyou", "love", "lover",
	"monkey", "dragon", "shadow", "sunshine", "princess", "football", "baseball", "soccer",
	"hockey", "basketball", "superman", "batman", "spiderman", "starwars", "pokemon",
	"trustno", "whatever", "freedom", "hello", "hi", "abc", "abcd", "charlie", "michael",
	"jennifer", "jordan", "hunter", "ranger", "buster", "killer", "george", "andrew",
	"thomas", "robert", "daniel", "jessica", "ashley", "bailey", "maggie", "tigger",
	"ginger", "pepper", "cookie", "cheese", "chocolate", "banana", "apple", "orange",
	"purple", "flower", "summer", "winter", "spring", "autumn", "fall", "january",
	"february", "march", "april", "may", "june", "july", "august", "september", "october",
	"november", "december", "monday", "tuesday", "wednesday", "thursday", "friday",
	"saturday", "sunday", "matrix", "mustang", "harley", "ferrari", "porsche", "mercedes",
	"liverpool", "chelsea", "arsenal", "barcelona", "london", "paris", "berlin", "brasil",
	"brazil", "america", "canada", "mexico", "family", "friend", "friends", "forever",
	"angel", "baby", "lovely", "sweet", "sweetheart", "honey", "computer", "internet",
	"google", "microsoft", "windows", "apple", "samsung", "signet", "yubikey", "vault",
	"keepass", "bitcoin", "money", "pass", "god", "jesus", "blessed", "happy", "lucky",
	"magic", "mother", "father", "sister", "brother", "princesa", "senha", "contrasena",
	"motdepasse", "qwertyuiop", "asdfgh", "zxcvbn", "zxcvbnm", "starfish", "rainbow",
	"butterfly", "dolphin", "tiger", "lion", "eagle", "wolf", "cat", "dog", "puppy",
	"kitten", "batman", "merlin", "gandalf", "zelda", "mario", "minecraft", "fortnite",
};

// Rows of the keyboard (and the number row), for "qwerty" and "asdf".
const char *const ROWS[] = {
	"qwertyuiop", "asdfghjkl", "zxcvbnm", "1234567890", "qwertzuiop", "yxcvbnm",
	"azertyuiop", "qsdfghjklm", "wxcvbn", "1qaz2wsx3edc4rfv5tgb", "zaq1xsw2cde3vfr4",
};

double log2d(double x)
{
	return std::log(x) / std::log(2.0);
}

// log2 of "n choose k": the ways to pick which letters are capitals.
double log2Choose(int n, int k)
{
	if (k <= 0 || k >= n) {
		return 0;
	}
	double r = 0;
	for (int i = 1; i <= k; i++) {
		r += log2d((double)(n - k + i) / i);
	}
	return r;
}

const QSet<QString> &commonWords()
{
	static QSet<QString> words = [] {
		QSet<QString> s;
		for (const char *w : COMMON) {
			s.insert(QString::fromLatin1(w));
		}
		return s;
	}();
	return words;
}

// Look-alike swaps undone: "p@ssw0rd" reads as "password".
QChar unleet(QChar c)
{
	switch (c.unicode()) {
	case '@': case '4': return 'a';
	case '8': return 'b';
	case '(': return 'c';
	case '3': return 'e';
	case '6': case '9': return 'g';
	case '1': case '!': case '|': return 'i';
	case '0': return 'o';
	case '$': case '5': return 's';
	case '7': case '+': return 't';
	case '2': return 'z';
	default: return c;
	}
}

enum Kind { LETTERS, DIGITS, OTHER };

Kind kindOf(QChar c)
{
	if (c.isLetter()) {
		return LETTERS;
	}
	if (c.isDigit()) {
		return DIGITS;
	}
	return OTHER;
}

// How many different characters a guesser must try for each position.
double poolBits(const QString &password)
{
	bool lower = false, upper = false, digit = false, symbol = false, other = false;
	for (QChar c : password) {
		ushort u = c.unicode();
		if (u >= 'a' && u <= 'z') {
			lower = true;
		} else if (u >= 'A' && u <= 'Z') {
			upper = true;
		} else if (u >= '0' && u <= '9') {
			digit = true;
		} else if (u >= 0x20 && u < 0x7f) {
			symbol = true;
		} else {
			other = true;
		}
	}
	int pool = (lower ? 26 : 0) + (upper ? 26 : 0) + (digit ? 10 : 0) + (symbol ? 33 : 0) +
		   (other ? 100 : 0);
	return pool > 1 ? log2d(pool) : 1;
}

// The same unit over and over: "aaaa", "abab", "123123".
int repeatUnit(const QString &s)
{
	int n = s.size();
	for (int len = 1; len <= n / 2; len++) {
		if (n % len != 0) {
			continue;
		}
		bool same = true;
		for (int i = len; i < n && same; i++) {
			same = s.at(i) == s.at(i - len);
		}
		if (same) {
			return len;
		}
	}
	return 0;
}

// "abcd", "4321", "mnop": each character one up (or down) from the last.
bool isSequence(const QString &s)
{
	if (s.size() < 3) {
		return false;
	}
	int step = s.at(1).unicode() - s.at(0).unicode();
	if (step != 1 && step != -1) {
		return false;
	}
	for (int i = 2; i < s.size(); i++) {
		if (s.at(i).unicode() - s.at(i - 1).unicode() != step) {
			return false;
		}
	}
	return true;
}

// Part of a keyboard row, forwards or backwards: "qwerty", "lkjh".
bool isKeyboardRow(const QString &lower)
{
	if (lower.size() < 4) {
		return false;
	}
	QString reversed;
	for (int i = lower.size() - 1; i >= 0; i--) {
		reversed.append(lower.at(i));
	}
	for (const char *row : ROWS) {
		QString r = QString::fromLatin1(row);
		if (r.contains(lower) || r.contains(reversed)) {
			return true;
		}
	}
	return false;
}

// Does a run of letters look like it could be words (pronounceable)
// rather than random letters?
bool looksLikeWords(const QString &lower)
{
	int vowels = 0;
	int consonantRun = 0;
	int longestConsonantRun = 0;
	for (QChar c : lower) {
		bool vowel = QString("aeiouy").contains(c) || c.unicode() > 0x7f;
		if (vowel) {
			vowels++;
			consonantRun = 0;
		} else {
			consonantRun++;
			longestConsonantRun = qMax(longestConsonantRun, consonantRun);
		}
	}
	double ratio = (double)vowels / lower.size();
	return ratio >= 0.25 && ratio <= 0.7 && longestConsonantRun <= 4;
}

// Extra guesses for capitals: none for all small letters, one for a
// capital first letter or all capitals, else which letters are capitals.
double caseBits(const QString &run)
{
	int upper = 0;
	for (QChar c : run) {
		if (c.isUpper()) {
			upper++;
		}
	}
	if (upper == 0) {
		return 0;
	}
	if (upper == run.size() || (upper == 1 && run.at(0).isUpper())) {
		return 1;
	}
	return log2Choose(run.size(), upper);
}

struct Token {
	QString text;
	Kind kind;
};

QVector<Token> tokenize(const QString &s)
{
	QVector<Token> tokens;
	for (QChar c : s) {
		Kind k = kindOf(c);
		if (tokens.isEmpty() || tokens.last().kind != k) {
			tokens.append(Token{QString(c), k});
		} else {
			tokens.last().text.append(c);
		}
	}
	return tokens;
}

// The guesses for one run of letters, digits or other characters, if it
// matches a pattern. Returns a negative number if it matches none; the
// run is then counted as random characters.
double patternBits(const Token &t, bool last, double randomBits)
{
	const QString &s = t.text;
	QString lower = s.toLower();
	int n = s.size();

	int unit = repeatUnit(lower);
	if (unit > 0) {
		Token part{s.left(unit), t.kind};
		double b = patternBits(part, last, randomBits);
		if (b < 0) {
			b = unit * randomBits;
		}
		return b + log2d(n / unit);
	}
	if (isSequence(lower)) {
		return log2d(26) + 1 + log2d(n);
	}
	if (isKeyboardRow(lower)) {
		return 5 + log2d(n);
	}

	switch (t.kind) {
	case LETTERS: {
		if (commonWords().contains(lower)) {
			return log2d(commonWords().size()) + caseBits(s);
		}
		if (n >= 3 && looksLikeWords(lower)) {
			// About 2.2 bits a letter for ordinary words and names
			// (a 7-letter word is about one in 40,000), at least 11.
			double words = qMax(11.0, 2.2 * n);
			return qMin(words, n * log2d(26)) + caseBits(s);
		}
		return -1;
	}
	case DIGITS: {
		if (n == 4) {
			int year = s.toInt();
			if (year >= 1900 && year <= 2099) {
				return log2d(200);
			}
		}
		if (n == 2) {
			return log2d(100);
		}
		if (n == 6 || n == 8) {
			// Could be a date (ddmmyy, yyyymmdd and so on).
			return log2d(36500.0 * 6);
		}
		return -1;
	}
	case OTHER:
		if (n == 1) {
			// A single space, dash or dot between words, or one symbol
			// at the end ("!") is among the first things tried.
			if (s == " " || s == "-" || s == "_" || s == "." || s == ",") {
				return 2;
			}
			if (last) {
				return 3;
			}
		}
		return -1;
	}
	return -1;
}

double estimateBits(const QString &password)
{
	double randomBits = poolBits(password);
	QVector<Token> tokens = tokenize(password);
	double bits = 0;
	int patterns = 0;
	QString separator;
	for (int i = 0; i < tokens.size(); i++) {
		const Token &t = tokens.at(i);
		// The same separator again ("one two three") adds nothing new.
		if (t.kind == OTHER && t.text.size() == 1 && t.text == separator) {
			continue;
		}
		double b = patternBits(t, i == tokens.size() - 1, randomBits);
		if (b < 0) {
			bits += t.text.size() * randomBits;
		} else {
			bits += qMin(b, t.text.size() * randomBits);
			patterns++;
		}
		if (t.kind == OTHER && t.text.size() == 1) {
			separator = t.text;
		}
	}
	// A guesser also has to find the order of the parts.
	if (patterns > 1) {
		bits += log2d(patterns);
	}
	return qMin(bits, password.size() * randomBits);
}

} // namespace

PasswordStrength ratePassword(const QString &password)
{
	PasswordStrength r;
	if (password.isEmpty()) {
		r.label = "Too weak";
		r.advice = "Use 5 or 6 random, unrelated words, like \u201ctulip anchor velvet orbit canyon\u201d.";
		return r;
	}

	// The password as typed, and with look-alike swaps undone (each
	// swap costs the guesser a little).
	double bits = estimateBits(password);
	QString plain;
	int swaps = 0;
	for (QChar c : password) {
		QChar p = unleet(c);
		if (p != c) {
			swaps++;
		}
		plain.append(p);
	}
	if (swaps > 0) {
		bits = qMin(bits, estimateBits(plain) + swaps);
	}

	// The whole thing is a common password, maybe with digits or
	// symbols after it ("password123!").
	QString core = plain.toLower();
	int end = core.size();
	while (end > 0 && !core.at(end - 1).isLetter()) {
		end--;
	}
	if (end > 0 && commonWords().contains(core.left(end))) {
		double tail = end < core.size() ? estimateBits(password.mid(end)) : 0;
		bits = qMin(bits, log2d(commonWords().size()) + qMin(tail, 20.0));
	}

	r.bits = bits;
	if (bits < MIN_PASSWORD_BITS) {
		r.rating = PASSWORD_TOO_WEAK;
		r.label = "Too weak";
		r.advice = "This would be quick to guess. Use 5 or 6 random, unrelated words, like "
			   "\u201ctulip anchor velvet orbit canyon\u201d.";
	} else if (bits < GOOD_PASSWORD_BITS) {
		r.rating = PASSWORD_FAIR;
		r.label = "Fair";
		r.advice = "Allowed, but a few more random words would make it much harder to guess.";
	} else if (bits < STRONG_PASSWORD_BITS) {
		r.rating = PASSWORD_GOOD;
		r.label = "Good";
		r.advice = "One more random word would make it strong.";
	} else {
		r.rating = PASSWORD_STRONG;
		r.label = "Strong";
	}
	return r;
}

namespace {

CharacterType typeOfCodePoint(char32_t u)
{
	if (QChar::isDigit(u)) {
		return CHAR_DIGIT;
	}
	if (QChar::isLetter(u)) {
		return QChar::isUpper(u) || QChar::isTitleCase(u) ? CHAR_UPPER : CHAR_LOWER;
	}
	return CHAR_SYMBOL;
}

} // namespace

CharacterType characterType(QChar c)
{
	return typeOfCodePoint(c.unicode());
}

CharacterCounts countCharacters(const QString &password)
{
	CharacterCounts n;
	for (int i = 0; i < password.size(); i++) {
		char32_t u = password.at(i).unicode();
		if (QChar::isHighSurrogate(u) && i + 1 < password.size() && password.at(i + 1).isLowSurrogate()) {
			// One character outside the first 65,536, like an emoji.
			u = QChar::surrogateToUcs4(password.at(i), password.at(i + 1));
			i++;
		}
		n.count[typeOfCodePoint(u)]++;
		n.length++;
	}
	return n;
}

} // namespace HwKey

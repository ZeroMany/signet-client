#ifndef CHALLENGEREFRESH_H
#define CHALLENGEREFRESH_H

// Refreshes the YubiKey challenge straight after an unlock, once the
// number of days set in Settings has passed.
//
// The Signet keeps the salt the challenge is built from, side by side with
// its vault key locked under "password + the YubiKey's answer". A refresh
// picks a new random salt and re-locks the vault key under the answer to
// the new challenge, in one step on the device. The password, the YubiKey
// slot secret and every YubiKey programmed with it stay the same, so backup
// YubiKeys, the recovery secret and other computers keep working. What
// changes is that an answer (or login key) recorded before the refresh no
// longer unlocks this Signet.
//
// Because the Signet was just unlocked, the current login key is already
// known: the user only touches the YubiKey once (for the new challenge) and
// holds the Signet's button to confirm.

#include <QObject>
#include <QByteArray>
#include <QString>
#include <QPointer>

#include "signetapplication.h"

class QWidget;
class ButtonWaitDialog;
struct signetdevCmdRespInfo;

namespace HwKey {
class Rekey;
}

class ChallengeRefresh : public QObject
{
	Q_OBJECT
public:
	// `password` and `loginKey` are what the Signet was just unlocked with.
	// They are wiped as soon as they have been used, or when this object
	// goes away.
	ChallengeRefresh(QWidget *parent, const QString &password, const QByteArray &loginKey,
			 int daysSinceLast);
	~ChallengeRefresh() override;

	// Asks the user ("Refresh now" or "Later"), then does the refresh.
	void start();
signals:
	void refreshed();  // the Signet now uses a new challenge
	void notify(const QString &title, const QString &text); // a note for the main window
	void finished();   // done, whatever the outcome; safe to delete
	void abort();
private slots:
	void keysReady(int status);
	void buttonDialogFinished(int code);
	void signetdevCmdResp(signetdevCmdRespInfo info);
private:
	void done();
	void wipeSecrets();

	QWidget *m_parent;
	QString m_password;
	QByteArray m_loginKey;
	int m_days;
	int m_slot;
	HwKey::Rekey *m_rekey;
	QPointer<ButtonWaitDialog> m_buttonDialog;
	int m_signetdevCmdToken;
	QByteArray m_newHashfn;
	QByteArray m_newSalt;
	bool m_done;
};

#endif

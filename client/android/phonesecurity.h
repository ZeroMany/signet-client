#ifndef PHONESECURITY_H
#define PHONESECURITY_H

// Security helpers for the phone app, matching what the desktop app does
// (see desktop/safeactions.* and desktop/main.cpp):
// - copied passwords are marked as sensitive (Android 13+ then hides them
//   from the clipboard preview and keyboard suggestions) and cleared
//   again after 30 seconds, and on lock;
// - no crash dumps, which could hold passwords.

#include <QString>

namespace PhoneSecurity {

// How long a copied value stays on the clipboard.
const int clipboardClearSeconds = 30;

void copySecret(const QString &text);
void copyText(const QString &text);
// Clears the clipboard if it may still hold a password this app copied.
// Called on lock.
void clearClipboard();

void disableCrashDumps();

}

#endif

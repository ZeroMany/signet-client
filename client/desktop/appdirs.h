#ifndef APPDIRS_H
#define APPDIRS_H

#include <QString>

//
// Decides where Signet keeps its own files. The desktop app is portable:
// every setting is in one file, config.json, in the folder that holds the
// program, so the program and its settings stay together (on a USB
// stick, for example). An imported icon pack goes in icon-pack/ next to it.
//
//   Windows and Linux: the folder of signet-vibe.exe or signet-vibe
//   Linux AppImage:    the folder of the .AppImage file
//   Mac:               the folder that holds Signet Vibe.app (writing inside
//                      the app would break its signature)
//
// Before 1.0 Beta 3, the settings could also be in a per-user folder
// (%LOCALAPPDATA%\signet, ~/.config/signet or ~/Library/Preferences/signet).
// moveOldSettings() brings them over once.
//
namespace AppDirs
{
	// Folder holding config.json and icon-pack/, without a trailing slash.
	QString configDir();

	// The full path of config.json.
	QString configFile();

	// Why Signet can't keep its settings in configDir(), in a sentence
	// for the person, or an empty string when it can. Checked once.
	QString folderProblem();

	// If there is no config.json in configDir() yet but an older version
	// left one in the per-user folder, moves it (and its icon pack) here.
	// The files are copied and checked before the old ones are deleted.
	// Returns true if settings were moved.
	bool moveOldSettings();

	// Writes config.json in one go: it's either the old file or the
	// complete new one, never half written.
	bool writeConfig(const QByteArray &data);
}

#endif // APPDIRS_H

#include "appdirs.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

static const char *s_configFile = "config.json";
static const char *s_iconPackDir = "icon-pack";

// Worked out once, because configDir() is called often (for example each
// time an icon is looked up).
static QString s_configDir;
static bool s_problemChecked = false;
static QString s_problem;

QString AppDirs::configDir()
{
	if (s_configDir.isEmpty()) {
		QString dir = QDir::cleanPath(QCoreApplication::applicationDirPath());
#if defined(Q_OS_MACOS)
		// .../Signet Vibe.app/Contents/MacOS: use the folder that holds the .app.
		if (dir.endsWith(".app/Contents/MacOS")) {
			dir = QDir::cleanPath(dir + "/../../..");
		}
#elif defined(Q_OS_LINUX)
		// An AppImage runs from a read-only mount; use the folder of the
		// .AppImage file itself.
		QString appImage = qEnvironmentVariable("APPIMAGE");
		if (!appImage.isEmpty()) {
			dir = QFileInfo(appImage).absolutePath();
		}
#endif
		s_configDir = dir;
	}
	return s_configDir;
}

QString AppDirs::configFile()
{
	return configDir() + "/" + s_configFile;
}

// The folder older versions used when portable mode was off. It keeps the
// app's old name, because that's where those settings are.
static QString oldUserConfigDir()
{
	return QDir::cleanPath(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) +
			       "/signet");
}

// A config.json Signet wrote always has some of these. One without any is
// another program's, and mustn't be overwritten. (A file that isn't JSON
// at all is taken as a damaged one of Signet's.)
static bool isSignetConfig(const QString &file)
{
	QFile f(file);
	if (!f.open(QFile::ReadOnly)) {
		return true;
	}
	QByteArray data = f.readAll();
	QJsonParseError error;
	QJsonDocument doc = QJsonDocument::fromJson(data, &error);
	if (data.trimmed().isEmpty() || error.error != QJsonParseError::NoError) {
		return true;
	}
	if (!doc.isObject()) {
		return false;
	}
	QJsonObject obj = doc.object();
	for (const char *key : {"autoLockMinutes", "windowGeometry", "keyboardLayouts", "theme",
				"localBackupPath", "portable"}) {
		if (obj.contains(QLatin1String(key))) {
			return true;
		}
	}
	return false;
}

// Checks we can really create files in a folder: QFileInfo::isWritable()
// is unreliable on Windows (it ignores folder permissions).
static bool canWriteTo(const QString &dir)
{
	QFile probe(dir + "/.signet-write-test");
	bool ok = probe.open(QFile::WriteOnly) && probe.write("x", 1) == 1;
	probe.close();
	probe.remove();
	return ok;
}

QString AppDirs::folderProblem()
{
	if (s_problemChecked) {
		return s_problem;
	}
	s_problemChecked = true;
	QString dir = configDir();
	QString where = QDir::toNativeSeparators(dir);
#ifdef Q_OS_MACOS
	// macOS runs a downloaded app that hasn't been moved from a hidden,
	// read-only copy ("App Translocation").
	if (dir.contains("/AppTranslocation/")) {
		s_problem = "macOS is running Signet Vibe from a temporary copy that can\u2019t be changed, so Signet Vibe "
			    "can\u2019t save its settings. Quit Signet Vibe, move Signet Vibe.app to another folder in "
			    "Finder (for example Applications), then open it from there.";
		return s_problem;
	}
#endif
	if (QFile::exists(configFile()) && !isSignetConfig(configFile())) {
		s_problem = "Signet Vibe keeps its settings in a file called config.json next to the program, but "
			    "the config.json in " + where + " belongs to another program. Put Signet Vibe in a folder "
			    "of its own.";
	} else if (!canWriteTo(dir)) {
		s_problem = "Signet Vibe keeps its settings in config.json next to the program, but it can\u2019t "
			    "write to " + where + ". Move Signet Vibe to a folder you can change, for example one "
			    "in your Documents or on a USB stick.";
	}
	return s_problem;
}

static bool sameContents(const QString &a, const QString &b)
{
	QFile fa(a), fb(b);
	if (!fa.open(QFile::ReadOnly) || !fb.open(QFile::ReadOnly)) {
		return false;
	}
	if (fa.size() != fb.size()) {
		return false;
	}
	while (!fa.atEnd()) {
		if (fa.read(65536) != fb.read(65536)) {
			return false;
		}
	}
	return true;
}

// Copies one file and checks the copy byte for byte.
static bool copyChecked(const QString &from, const QString &to)
{
	QFile::remove(to);
	return QFile::copy(from, to) && sameContents(from, to);
}

static bool copyDirChecked(const QString &from, const QString &to)
{
	QDir src(from);
	if (!QDir().mkpath(to)) {
		return false;
	}
	QDirIterator it(from, QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot,
			QDirIterator::Subdirectories);
	while (it.hasNext()) {
		QString file = it.next();
		QString target = to + "/" + src.relativeFilePath(file);
		if (!QDir().mkpath(QFileInfo(target).path()) || !copyChecked(file, target)) {
			return false;
		}
	}
	return true;
}

bool AppDirs::moveOldSettings()
{
	QString from = oldUserConfigDir();
	QString to = configDir();
	QString fromConfig = from + "/" + s_configFile;
	if (QDir(from) == QDir(to) || QFile::exists(configFile()) || !QFile::exists(fromConfig) ||
	    !folderProblem().isEmpty()) {
		return false;
	}
	QString fromPack = from + "/" + s_iconPackDir;
	QString toPack = to + "/" + s_iconPackDir;
	bool movePack = QDir(fromPack).exists() && !QDir(toPack).exists();

	// The icon pack first and config.json last, so a config.json here
	// means everything arrived.
	bool ok = !movePack || copyDirChecked(fromPack, toPack);
	ok = ok && copyChecked(fromConfig, configFile());
	if (!ok) {
		// Undo the partial copy and leave the old files alone.
		QFile::remove(configFile());
		if (movePack) {
			QDir(toPack).removeRecursively();
		}
		return false;
	}
	// Everything is here now, so the old copies can go. If deleting
	// fails, the settings are still safe here.
	if (movePack) {
		QDir(fromPack).removeRecursively();
	}
	QFile::remove(fromConfig);
	QDir().rmdir(from); // only if it's now empty
	return true;
}

bool AppDirs::writeConfig(const QByteArray &data)
{
	QSaveFile file(configFile());
	if (!file.open(QIODevice::WriteOnly)) {
		return false;
	}
	if (file.write(data) != data.size()) {
		file.cancelWriting();
		return false;
	}
	return file.commit();
}

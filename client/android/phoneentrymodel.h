#ifndef PHONEENTRYMODEL_H
#define PHONEENTRYMODEL_H

// The accounts list on the phone ("entryModel" in QML) and its folders
// ("folderModel"), with the same search as the desktop app: names,
// usernames, websites and folders.
//
// Only what the list shows is kept here. Passwords are never in these
// models: copying one reads it from the Signet, after a button press.

#include <QAbstractListModel>
#include <QColor>
#include <QString>
#include <QVariantMap>
#include <QVector>

struct PhoneEntry {
	int uid = -1;
	QString title;
	QString user;   // the username, or the email if there's no username
	QString url;
	QString folder; // empty: not in a folder
};

class PhoneEntryModel : public QAbstractListModel
{
	Q_OBJECT
	// Accounts shown (after the folder and search).
	Q_PROPERTY(int count READ count NOTIFY countChanged)
	// All the accounts read from the Signet.
	Q_PROPERTY(int total READ total NOTIFY totalChanged)
	Q_PROPERTY(QString folder READ folder WRITE setFolder NOTIFY filterChanged)
	Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY filterChanged)
public:
	enum Roles {
		UidRole = Qt::UserRole + 1,
		TitleRole,
		UserRole,
		SiteRole,
		SubRole,
		FolderRole,
		LetterRole,
		TileColorRole
	};

	explicit PhoneEntryModel(QObject *parent = nullptr);

	QVariant data(const QModelIndex &index, int role) const override;
	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	QHash<int, QByteArray> roleNames() const override;

	int count() const { return m_shown.size(); }
	int total() const { return m_entries.size(); }
	QString folder() const { return m_folder; }
	void setFolder(const QString &folder);
	QString query() const { return m_query; }
	void setQuery(const QString &query);

	void setEntries(const QVector<PhoneEntry> &entries);
	void clear();
	const QVector<PhoneEntry> &entries() const { return m_entries; }
	const PhoneEntry *find(int uid) const;

	// One account by its id, for the details sheet: uid, title, user,
	// site, folder, letter, tileColor. Empty if it's gone.
	Q_INVOKABLE QVariantMap get(int uid) const;

	// Shared with the desktop app's list (desktop/entrylist.cpp), so an
	// account has the same tile on both.
	static QString siteOf(const QString &url);
	static QString letterOf(const QString &title);
	static QColor letterColor(const QString &title);
	static bool matches(const PhoneEntry &e, const QString &query);

signals:
	void countChanged();
	void totalChanged();
	void filterChanged();

private:
	void refilter();

	QVector<PhoneEntry> m_entries; // sorted by name
	QVector<int> m_shown;          // indexes into m_entries
	QString m_folder;
	QString m_query;
};

// "All" first (name ""), then each folder A to Z, with how many accounts
// it holds. Accounts without a folder only show under All, as on the
// desktop.
class PhoneFolderModel : public QAbstractListModel
{
	Q_OBJECT
	Q_PROPERTY(int count READ count NOTIFY countChanged)
public:
	enum Roles {
		NameRole = Qt::UserRole + 1, // "" for All
		LabelRole,
		CountRole
	};

	explicit PhoneFolderModel(QObject *parent = nullptr);

	QVariant data(const QModelIndex &index, int role) const override;
	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	QHash<int, QByteArray> roleNames() const override;

	int count() const { return m_names.size(); }
	void setEntries(const QVector<PhoneEntry> &entries);
	void clear();

signals:
	void countChanged();

private:
	QStringList m_names;
	QVector<int> m_counts;
};

#endif // PHONEENTRYMODEL_H

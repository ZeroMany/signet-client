#include "phoneentrymodel.h"

#include <QHash>
#include <QMap>
#include <QUrl>

#include <algorithm>

namespace {

bool nameLess(const QString &a, const QString &b)
{
	return QString::localeAwareCompare(a.toLower(), b.toLower()) < 0;
}

// Overwrites the text before it's freed, as the rest of the app does with
// what it read from the Signet.
void wipe(QString &s)
{
	s.fill(QChar(0));
	s.clear();
}

}

PhoneEntryModel::PhoneEntryModel(QObject *parent) :
	QAbstractListModel(parent)
{
}

QHash<int, QByteArray> PhoneEntryModel::roleNames() const
{
	QHash<int, QByteArray> r;
	r.insert(UidRole, "uid");
	r.insert(TitleRole, "title");
	r.insert(UserRole, "user");
	r.insert(SiteRole, "site");
	r.insert(SubRole, "sub");
	r.insert(FolderRole, "folder");
	r.insert(LetterRole, "letter");
	r.insert(TileColorRole, "tileColor");
	return r;
}

QString PhoneEntryModel::siteOf(const QString &url)
{
	QString text = url.trimmed();
	if (text.isEmpty()) {
		return QString();
	}
	QUrl u = QUrl::fromUserInput(text);
	QString host = u.host();
	if (host.isEmpty()) {
		return text;
	}
	if (host.startsWith("www.")) {
		host = host.mid(4);
	}
	return host;
}

QString PhoneEntryModel::letterOf(const QString &title)
{
	for (QChar ch : title.trimmed()) {
		if (ch.isLetterOrNumber()) {
			return QString(ch.toUpper());
		}
	}
	return QString("?");
}

QColor PhoneEntryModel::letterColor(const QString &title)
{
	static const char *colors[] = {
		"#7FB2FF", "#F28DB2", "#7DD37F", "#F4A261",
		"#A99BFF", "#5FD4C4", "#E3B65C", "#D59BF6"
	};
	uint h = qHash(title.trimmed().toLower());
	return QColor(colors[h % 8]);
}

bool PhoneEntryModel::matches(const PhoneEntry &e, const QString &query)
{
	QString q = query.trimmed();
	if (q.isEmpty()) {
		return true;
	}
	return e.title.contains(q, Qt::CaseInsensitive) ||
	       e.user.contains(q, Qt::CaseInsensitive) ||
	       siteOf(e.url).contains(q, Qt::CaseInsensitive) ||
	       e.folder.contains(q, Qt::CaseInsensitive);
}

QVariant PhoneEntryModel::data(const QModelIndex &index, int role) const
{
	if (index.row() < 0 || index.row() >= m_shown.size()) {
		return QVariant();
	}
	const PhoneEntry &e = m_entries.at(m_shown.at(index.row()));
	switch (role) {
	case Qt::DisplayRole:
	case TitleRole:
		return e.title;
	case UidRole:
		return e.uid;
	case UserRole:
		return e.user;
	case SiteRole:
		return siteOf(e.url);
	case SubRole: {
		QString site = siteOf(e.url);
		if (!e.user.isEmpty() && !site.isEmpty()) {
			return e.user + QString::fromUtf8(" · ") + site;
		}
		return e.user.isEmpty() ? site : e.user;
	}
	case FolderRole:
		return e.folder;
	case LetterRole:
		return letterOf(e.title);
	case TileColorRole:
		return letterColor(e.title);
	default:
		return QVariant();
	}
}

int PhoneEntryModel::rowCount(const QModelIndex &parent) const
{
	if (parent.isValid()) {
		return 0;
	}
	return m_shown.size();
}

void PhoneEntryModel::setFolder(const QString &folder)
{
	if (folder == m_folder) {
		return;
	}
	m_folder = folder;
	refilter();
	emit filterChanged();
}

void PhoneEntryModel::setQuery(const QString &query)
{
	if (query == m_query) {
		return;
	}
	m_query = query;
	refilter();
	emit filterChanged();
}

void PhoneEntryModel::setEntries(const QVector<PhoneEntry> &entries)
{
	clear();
	m_entries = entries;
	std::stable_sort(m_entries.begin(), m_entries.end(), [](const PhoneEntry &a, const PhoneEntry &b) {
		return nameLess(a.title, b.title);
	});
	refilter();
	emit totalChanged();
}

void PhoneEntryModel::clear()
{
	beginResetModel();
	for (PhoneEntry &e : m_entries) {
		wipe(e.title);
		wipe(e.user);
		wipe(e.url);
		wipe(e.folder);
	}
	m_entries.clear();
	m_shown.clear();
	wipe(m_query);
	m_folder.clear();
	endResetModel();
	emit totalChanged();
	emit countChanged();
	emit filterChanged();
}

void PhoneEntryModel::refilter()
{
	beginResetModel();
	m_shown.clear();
	for (int i = 0; i < m_entries.size(); i++) {
		const PhoneEntry &e = m_entries.at(i);
		if ((m_folder.isEmpty() || e.folder == m_folder) && matches(e, m_query)) {
			m_shown.append(i);
		}
	}
	endResetModel();
	emit countChanged();
}

const PhoneEntry *PhoneEntryModel::find(int uid) const
{
	for (const PhoneEntry &e : m_entries) {
		if (e.uid == uid) {
			return &e;
		}
	}
	return nullptr;
}

QVariantMap PhoneEntryModel::get(int uid) const
{
	QVariantMap m;
	const PhoneEntry *e = find(uid);
	if (!e) {
		return m;
	}
	m.insert("uid", e->uid);
	m.insert("title", e->title);
	m.insert("user", e->user);
	m.insert("site", siteOf(e->url));
	m.insert("folder", e->folder);
	m.insert("letter", letterOf(e->title));
	m.insert("tileColor", letterColor(e->title));
	return m;
}

PhoneFolderModel::PhoneFolderModel(QObject *parent) :
	QAbstractListModel(parent)
{
}

QHash<int, QByteArray> PhoneFolderModel::roleNames() const
{
	QHash<int, QByteArray> r;
	r.insert(NameRole, "name");
	r.insert(LabelRole, "label");
	r.insert(CountRole, "count");
	return r;
}

QVariant PhoneFolderModel::data(const QModelIndex &index, int role) const
{
	if (index.row() < 0 || index.row() >= m_names.size()) {
		return QVariant();
	}
	const QString &name = m_names.at(index.row());
	switch (role) {
	case NameRole:
		return name;
	case Qt::DisplayRole:
	case LabelRole:
		return name.isEmpty() ? QString("All") : name;
	case CountRole:
		return m_counts.at(index.row());
	default:
		return QVariant();
	}
}

int PhoneFolderModel::rowCount(const QModelIndex &parent) const
{
	if (parent.isValid()) {
		return 0;
	}
	return m_names.size();
}

void PhoneFolderModel::setEntries(const QVector<PhoneEntry> &entries)
{
	QMap<QString, int> folders;
	for (const PhoneEntry &e : entries) {
		if (!e.folder.isEmpty()) {
			folders[e.folder]++;
		}
	}
	QStringList names = folders.keys();
	std::sort(names.begin(), names.end(), nameLess);

	beginResetModel();
	m_names.clear();
	m_counts.clear();
	m_names.append(QString());
	m_counts.append(entries.size());
	for (const QString &name : names) {
		m_names.append(name);
		m_counts.append(folders.value(name));
	}
	endResetModel();
	emit countChanged();
}

void PhoneFolderModel::clear()
{
	beginResetModel();
	m_names.clear();
	m_counts.clear();
	endResetModel();
	emit countChanged();
}

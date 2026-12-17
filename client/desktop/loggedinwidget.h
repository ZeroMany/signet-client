#ifndef LOGGEDINWIDGET_H
#define LOGGEDINWIDGET_H

#include <QObject>
#include <QWidget>
#include <QList>
#include <QUrl>
#include <QMap>
#include <QVector>
#include <QSet>
#include <QIcon>
#include <QTimer>

class MainWindow;
class ButtonWaitWidget;
class QLabel;
class QProgressBar;
class QVBoxLayout;
class Sidebar;
class SidebarGrip;
class EntryList;
class SearchField;
class ToastCard;
class ShortcutBar;
class ThemeButton;
class DevicePage;
class SettingsPage;
class QStackedWidget;
#include <map>

struct account;
struct block;
struct esdbEntry;

class esdbGenericModule;
class esdbGenericTypeModule;
class QUrl;
#include "signetapplication.h"
#include "esdbtypemodule.h"
#include "esdbaccountmodule.h"
#include "esdbbookmarkmodule.h"
#include "../desktop/mainwindow.h"
#include "entryiconprovider.h"

class EsdbActionBar;
struct genericTypeDesc;

//
// The main window while the Signet is unlocked: the sidebar, and the
// list of accounts (or bookmarks, or other entries) with its search box,
// button prompt and notes at the bottom.
//
// The action bars (AccountActionBar and so on) still do the work with
// the device; they are kept hidden and this widget calls them.
//
class LoggedInWidget : public QWidget
{
	Q_OBJECT
	QIcon m_genericIcon;
	MainWindow *m_mainWindow;

	EntryIconProvider m_iconProvider;
	QMap<int, esdbEntry *> m_entries;

	// Wipes opened passwords and other hidden fields from memory a short
	// time after they were last read from the device.
	QTimer m_clearSecretsTimer;
	void secretsInMemory();

	struct typeData {
		esdbTypeModule *module;
		QMap<int, esdbEntry *> *entries;
		EsdbActionBar *actionBar;
		typeData(esdbTypeModule *_module);
		~typeData();
	};

	typeData *m_activeType;

	void entryIconCheck(esdbEntry *acct);

	bool m_populating;
	int m_populatingCantRead;
	int m_populatingDamaged;
	// Ids of entries on the device that we could not read (damaged or from
	// a newer client). They are never offered as "free" ids, so creating a
	// new entry can't overwrite them.
	QSet<int> m_unreadableIds;

	QProgressBar *m_loadingProgress;

	esdbAccountModule *m_accounts;
	esdbBookmarkModule *m_bookmarks;
	esdbGenericTypeModule *m_genericTypeModule;
	std::vector<esdbGenericModule *> m_genericModules;
	int m_signetdevCmdToken;

	int m_id;
	int m_taskIntent;
	EsdbActionBar *m_taskActionBar;

	bool m_writeEnabled;
	bool m_typeEnabled;

	void getEntryDone(int id, int code, block *, bool task);
	int entryToIndex(esdbEntry *entry);
	EsdbActionBar *getActionBarByEntry(esdbEntry *entry);
	EsdbActionBar *getActiveActionBar();
	esdbTypeModule *getTypeModule(enum esdbTypes type);
	void addGenericType(genericTypeDesc *genericTypeDesc_);
	QList<typeData *> m_typeData;
	typeData *m_miscTypeData;
	typeData *m_genericTypeData;
public:
	const std::vector<esdbGenericModule *> &getGenericModules() const;
	enum ID_TASK {
		ID_TASK_NONE,
		ID_TASK_DELETE,
		ID_TASK_READ
	} m_idTask;
	esdbTypeModule *esdbEntryToModule(esdbEntry *entry);
	explicit LoggedInWidget(QProgressBar *loading_progress, MainWindow *mw, QWidget *parent = 0);
	~LoggedInWidget();
	void finishTask();
	bool beginIDTask(int id, enum ID_TASK task, int intent, EsdbActionBar *bar);
	ButtonWaitWidget *beginButtonWait(QString action, bool longPress);
	// How many entries were read from the Signet.
	int entryCount() const
	{
		return m_entries.size();
	}
	void endButtonWait();
	void getSelectedAccountRect(QRect &r);
	int getUnusedId(const QSet<int> &reserved);
	int getUnusedId();
	int getUnusedTypeId(const QSet<int> &reserved);
	int getUnusedTypeId();
	esdbEntry *findEntry(QString type, QString name) const;
	const QMap<int, esdbEntry *> *entryToEntryMap(esdbEntry *entry);

	QList<esdbTypeModule *> getTypeModules();
	const QMap<int, esdbEntry *> *typeNameToEntryMap(QString name);
	void getCurrentGroups(QString typeName, QStringList &groups);
	ButtonWaitWidget *getButtonWaitWidget() const
	{
		return m_buttonWaitWidget;
	}

	// Device and backups, opened from the sidebar.
	// A short note at the bottom of the window, like "Master password
	// changed".
	void notifyDone(const QString &title, const QString &text);
	DevicePage *devicePage() const
	{
		return m_devicePage;
	}
	void showDevicePage();
	bool devicePageShown() const;

	// Settings, opened from the sidebar. With backups, it scrolls to
	// Automatic backups.
	void showSettingsPage(bool backups = false);
	bool settingsPageShown() const;

	// The action bars say what they did, for the note at the bottom.
	void noteCopied(esdbEntry *entry, bool username, bool password);
	void noteTyped(esdbEntry *entry, bool username, bool password);
	void noteRevealed(esdbEntry *entry, const QString &password);

	// Things you can do with an entry, from its row, its ... menu or a
	// keyboard shortcut.
	enum EntryAction {
		ACT_NONE,
		ACT_COPY_USERNAME,
		ACT_COPY_EMAIL,
		ACT_COPY_PASSWORD,
		ACT_TYPE_LOGIN,
		ACT_TYPE_USERNAME,
		ACT_TYPE_PASSWORD,
		ACT_REVEAL,
		ACT_HIDE,
		ACT_OPEN_WEBSITE,
		ACT_OPEN,
		ACT_EDIT,
		ACT_DELETE,
		ACT_PIN
	};
signals:
	void abort();
	void enterDeviceState(int);
	void background();
	// The sidebar's Lock now, Lock and exit and About Signet. Settings
	// is a page of its own.
	void lockRequested();
	void lockAndExitRequested();
	void aboutRequested();
public slots:
	void open();
	void reloadIcons();
	void entryChanged(int id);
	void signetdevReadUIdResp(signetdevCmdRespInfo info, QByteArray data, QByteArray mask);
	void signetdevCmdResp(signetdevCmdRespInfo info);
	void signetdevReadAllUIdsResp(signetdevCmdRespInfo info, int id, QByteArray data, QByteArray mask);
	void entryCreated(QString typeName, esdbEntry *entry);
	void selectEntry(esdbEntry *);
	void newEntryUI();
	void signetDevEvent(int);
protected:
	void showEvent(QShowEvent *event) override;
	void resizeEvent(QResizeEvent *event) override;
	void paintEvent(QPaintEvent *event) override;
	bool eventFilter(QObject *watched, QEvent *event) override;
private slots:
	void clearSecrets();
	void sidebarActivated(const QString &key);
	void searchEdited(const QString &text);
	void listActionClicked(esdbEntry *entry, int action);
	void listMenuRequested(esdbEntry *entry);
	void listSelectionChanged(esdbEntry *entry);
	void listTypedForSearch(QKeyEvent *event);
	void listBackToSearch();
	void toggleSort();
	void tick();
	void clearRowState();
	void clearClipboardNow();
	void buttonWaitTimeLeft(int seconds);
	void gripDragStarted();
	void gripDragged(int dx);
	void gripReset();
	void gripStepped(int direction);
	void shortcutCopyUsername();
	void shortcutCopyPassword();
	void shortcutTypeLogin();
	void shortcutOpenWebsite();
	void shortcutSearch();
	void saveViewSettings();
	void deviceBusy(bool busy);
	void listSpacingChanged(bool compact);
private:
	ButtonWaitWidget *m_buttonWaitWidget;
	int m_socketId;
	QStringList m_requestedFields;

	// The new look
	Sidebar *m_sidebar;
	SidebarGrip *m_grip;
	QStackedWidget *m_pages;  // the list, Device and backups, or Settings
	QWidget *m_main;
	DevicePage *m_devicePage;
	SettingsPage *m_settingsPage;
	QLabel *m_titleLabel;
	QLabel *m_countLabel;
	ThemeButton *m_sortButton;
	ThemeButton *m_newButton;
	SearchField *m_search;
	EntryList *m_list;
	QVBoxLayout *m_bottomLayout;
	ToastCard *m_toast;
	ToastCard *m_pageToast; // over the Device and Settings pages
	ShortcutBar *m_shortcutBar;

	// The page: a type of entry, and for accounts maybe one folder.
	bool m_folderActive;
	QString m_folder;
	bool m_zToA;
	QSet<int> m_pins;
	int m_sidebarWidth;       // what the user chose, in design pixels
	int m_sidebarShown;       // what fits, in design pixels
	int m_dragStartWidth;
	QTimer m_saveTimer;

	// The action that is waiting for the Signet button, so its row
	// button can say "Press button" and the note can say what happened.
	esdbEntry *m_pendingEntry;
	int m_pendingAction;
	esdbEntry *m_rowStateEntry;
	int m_rowStateAction;
	int m_rowState;
	QTimer m_rowStateTimer;

	QTimer m_tickTimer;
	int m_clipLeft;
	bool m_toastIsClip;
	esdbEntry *m_revealEntry;
	QString m_revealPassword;
	int m_revealLeft;

	bool busy() const;
	// The list of entries is on the screen (not Device and backups).
	bool listShown() const;
	void showListPage();
	bool isAccountsPage() const;
	bool isTypesPage() const;
	QString pageKey() const;
	typeData *typeDataByName(const QString &name) const;
	void setPage(typeData *t, bool folderActive, const QString &folder);
	void rebuildSidebar();
	void refreshList(bool selectFirst);
	void updateHeader();
	void updateShortcutBar();
	int matchScore(esdbEntry *entry, const QString &query) const;
	void applySidebarWidth();
	void placeGrip();
	void runAction(esdbEntry *entry, int action);
	bool invokeBar(esdbEntry *entry, const char *slot);
	void showEntryMenu(esdbEntry *entry, const QRect &anchor);
	void setRowState(esdbEntry *entry, int action, int state);
	void showToast(int icon, const QString &title, const QString &text, bool canClear = false);
	void hideReveal();
	void forgetEntry(esdbEntry *entry);
	void loadViewSettings();
	QString typeLabel(typeData *t) const;
	QString itemWord(typeData *t, int count) const;
};

#endif // LOGGEDINWIDGET_H

#include "loggedinwidget.h"
#include "devicepage.h"
#include "settingspage.h"
#include <QStackedWidget>

#include <QAction>
#include <QApplication>
#include <QBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QGuiApplication>
#include <QScreen>
#include <QProgressBar>
#include <QShortcut>
#include <QStringList>
#include <QSet>
#include <QUrl>
#include <algorithm>
#include "esdb.h"
#include "signetapplication.h"
#include "esdbactionbar.h"
#include "generictypedesc.h"
#include "esdbgenericmodule.h"
#include "generictype/esdbgenerictypemodule.h"
#include "generictype/generictypeactionbar.h"
#include "genericactionbar.h"
#include "bookmarkactionbar.h"
#include "accountactionbar.h"
#include "buttonwaitwidget.h"
#include "safeactions.h"
#include "theme.h"
#include "themebutton.h"
#include "sidebar.h"
#include "entrylist.h"
#include "searchfield.h"
#include "toastcard.h"
#include "account.h"

extern "C" {
#include "signetdev/host/signetdev.h"
};

#include "../desktop/mainwindow.h"

#include "bookmark.h"
#include "generic.h"

// Sidebar width limits, in design pixels. The main area keeps at least
// mainMinWidth, so the sidebar gets narrower in a narrow window.
static const int sidebarMinWidth = 248;
static const int sidebarMaxWidth = 360;
static const int mainMinWidth = 776;

// How long a revealed password stays on screen.
static const int revealSeconds = 60;

static QString revealLine(const QString &password, int secondsLeft)
{
	return password + QString::fromUtf8("   \u00b7   hides in ") + QString::number(secondsLeft) + " s";
}

LoggedInWidget::typeData::typeData(esdbTypeModule *_module) :
	module(_module),
	entries(nullptr),
	actionBar(nullptr)
{
	entries = new QMap<int, esdbEntry *>();
}

LoggedInWidget::typeData::~typeData()
{
	delete entries;
	delete module;
	actionBar->deleteLater();
}

void LoggedInWidget::getCurrentGroups(QString typeName, QStringList &groups)
{
	auto entryMap = typeNameToEntryMap(typeName);
	if (entryMap) {
		for (auto entry : *entryMap) {
			if (!groups.contains(entry->getPath())) {
				groups.append(entry->getPath());
			}
		}
	}
}

const std::vector<esdbGenericModule *> &LoggedInWidget::getGenericModules() const
{
	return m_genericModules;
}

LoggedInWidget::LoggedInWidget(QProgressBar *loading_progress, MainWindow *mw, QWidget *parent) : QWidget(parent),
	m_mainWindow(mw),
	m_activeType(nullptr),
	m_populating(true),
	m_populatingCantRead(0),
	m_populatingDamaged(0),
	m_loadingProgress(loading_progress),
	m_signetdevCmdToken(-1),
	m_id(-1),
	m_taskIntent(0),
	m_taskActionBar(nullptr),
	m_idTask(ID_TASK_NONE),
	m_buttonWaitWidget(nullptr),
	m_folderActive(false),
	m_zToA(false),
	m_sidebarWidth(sidebarMinWidth),
	m_sidebarShown(sidebarMinWidth),
	m_dragStartWidth(sidebarMinWidth),
	m_pendingEntry(nullptr),
	m_pendingAction(ACT_NONE),
	m_rowStateEntry(nullptr),
	m_rowStateAction(EntryList::NoAction),
	m_rowState(EntryList::Idle),
	m_clipLeft(0),
	m_toastIsClip(false),
	m_revealEntry(nullptr),
	m_revealLeft(0)
{
	m_genericIcon = QIcon(":images/generic-entry.png");

	m_clearSecretsTimer.setSingleShot(true);
	connect(&m_clearSecretsTimer, SIGNAL(timeout()), this, SLOT(clearSecrets()));

	genericTypeDesc *miscTypeDesc = new genericTypeDesc(-1);
	miscTypeDesc->name = "Misc";
	miscTypeDesc->typeId = 0;
	m_genericModules.push_back(new esdbGenericModule(miscTypeDesc));

	m_writeEnabled = true;
	m_typeEnabled = true;

	m_accounts = new esdbAccountModule();
	typeData *accountsTypeData = new typeData(m_accounts);
	accountsTypeData->actionBar = new AccountActionBar(this, m_writeEnabled, m_typeEnabled);
	m_typeData.push_back(accountsTypeData);

	m_bookmarks = new esdbBookmarkModule();
	typeData *bookmarksTypeData = new typeData(m_bookmarks);
	bookmarksTypeData->actionBar = new BookmarkActionBar(m_bookmarks, this, m_writeEnabled, m_typeEnabled);
	m_typeData.push_back(bookmarksTypeData);

	m_miscTypeData = new typeData(m_genericModules[0]);
	m_miscTypeData->actionBar = new GenericActionBar(this, m_miscTypeData->module, miscTypeDesc, m_writeEnabled, m_typeEnabled);
	m_typeData.push_back(m_miscTypeData);

	m_genericTypeModule = new esdbGenericTypeModule();
	m_genericTypeData = new typeData(m_genericTypeModule);
	m_genericTypeData->actionBar = new GenericTypeActionBar(this, m_genericTypeData->module, m_writeEnabled, m_typeEnabled);
	m_typeData.push_back(m_genericTypeData);

	m_activeType = accountsTypeData;

	for (auto iter : m_typeData) {
		connect(iter->actionBar, SIGNAL(background()), this, SIGNAL(background()));
		connect(iter->actionBar, SIGNAL(abort()), this, SIGNAL(abort()));
		iter->actionBar->hide();
	}

	SignetApplication *app = SignetApplication::get();

	connect(app, SIGNAL(signetdevCmdResp(signetdevCmdRespInfo)), this,
		SLOT(signetdevCmdResp(signetdevCmdRespInfo)));

	connect(app, SIGNAL(signetdevReadUIdResp(signetdevCmdRespInfo, QByteArray, QByteArray)), this,
		SLOT(signetdevReadUIdResp(signetdevCmdRespInfo, QByteArray, QByteArray)));

	connect(app, SIGNAL(signetdevReadAllUIdsResp(signetdevCmdRespInfo, int, QByteArray, QByteArray)), this,
		SLOT(signetdevReadAllUIdsResp(signetdevCmdRespInfo, int, QByteArray, QByteArray)));

	connect(IconPackNotifier::get(), SIGNAL(changed()), this, SLOT(reloadIcons()));

	loadViewSettings();

	//
	// The sidebar
	//
	m_sidebar = new Sidebar();
	m_sidebar->setDeviceName(m_mainWindow->deviceType() == SIGNETDEV_DEVICE_HC ? "Signet HC" : "Signet");
	connect(m_sidebar, SIGNAL(activated(QString)), this, SLOT(sidebarActivated(QString)));
	connect(m_sidebar, SIGNAL(lockNow()), this, SIGNAL(lockRequested()));
	connect(m_sidebar, SIGNAL(lockAndExit()), this, SIGNAL(lockAndExitRequested()));

	//
	// The main area
	//
	m_main = new QWidget();
	QVBoxLayout *main = new QVBoxLayout(m_main);
	main->setContentsMargins(Theme::px(24), Theme::px(28), Theme::px(24), 0);
	main->setSpacing(0);

	const Theme::Palette &c = Theme::colors();
	QHBoxLayout *header = new QHBoxLayout();
	header->setContentsMargins(Theme::px(8), 0, Theme::px(8), 0);
	header->setSpacing(Theme::px(12));
	QVBoxLayout *titles = new QVBoxLayout();
	titles->setContentsMargins(0, 0, 0, 0);
	titles->setSpacing(Theme::px(2));
	m_titleLabel = new QLabel();
	Theme::styleLabel(m_titleLabel, 24, 700, c.text);
	m_titleLabel->setTextFormat(Qt::PlainText);
	m_countLabel = new QLabel();
	Theme::styleLabel(m_countLabel, 13, 400, c.textSoft);
	m_countLabel->setTextFormat(Qt::PlainText);
	titles->addWidget(m_titleLabel);
	titles->addWidget(m_countLabel);
	header->addLayout(titles, 1);
	m_sortButton = new ThemeButton("A to Z", ThemeButton::Outline);
	m_sortButton->setIconName("sort");
	m_sortButton->setMetrics(40, 10, 13, 14);
	m_sortButton->setToolTip("Change the order of the list");
	connect(m_sortButton, SIGNAL(clicked()), this, SLOT(toggleSort()));
	header->addWidget(m_sortButton);
	m_newButton = new ThemeButton("New account", ThemeButton::Primary);
	m_newButton->setIconName("plus");
	m_newButton->setMetrics(40, 10, 14, 16);
	connect(m_newButton, SIGNAL(clicked()), this, SLOT(newEntryUI()));
	header->addWidget(m_newButton);
	main->addLayout(header);
	main->addSpacing(Theme::px(18));

	QHBoxLayout *searchRow = new QHBoxLayout();
	searchRow->setContentsMargins(Theme::px(8), 0, Theme::px(8), 0);
	m_search = new SearchField();
	connect(m_search->lineEdit(), SIGNAL(textEdited(QString)), this, SLOT(searchEdited(QString)));
	m_search->lineEdit()->installEventFilter(this);
	searchRow->addWidget(m_search);
	main->addLayout(searchRow);
	main->addSpacing(Theme::px(14));

	m_list = new EntryList();
	m_list->setGenericIconKey(m_genericIcon.cacheKey());
	m_list->setCompact(m_mainWindow->getSettings()->compactList);
	connect(m_list, SIGNAL(actionClicked(esdbEntry*,int)), this, SLOT(listActionClicked(esdbEntry*,int)));
	connect(m_list, SIGNAL(menuRequested(esdbEntry*)), this, SLOT(listMenuRequested(esdbEntry*)));
	connect(m_list, SIGNAL(selectionChanged(esdbEntry*)), this, SLOT(listSelectionChanged(esdbEntry*)));
	connect(m_list, SIGNAL(emptyButtonClicked()), this, SLOT(newEntryUI()));
	connect(m_list, SIGNAL(typedForSearch(QKeyEvent*)), this, SLOT(listTypedForSearch(QKeyEvent*)));
	connect(m_list, SIGNAL(backToSearch()), this, SLOT(listBackToSearch()));
	main->addWidget(m_list, 1);

	m_bottomLayout = new QVBoxLayout();
	m_bottomLayout->setContentsMargins(Theme::px(8), Theme::px(10), Theme::px(8), Theme::px(14));
	m_bottomLayout->setSpacing(Theme::px(10));
	m_pageToast = nullptr;
	m_toast = new ToastCard();
	connect(m_toast, SIGNAL(clearNow()), this, SLOT(clearClipboardNow()));
	m_bottomLayout->addWidget(m_toast);
	m_shortcutBar = new ShortcutBar();
	m_bottomLayout->addWidget(m_shortcutBar, 0, Qt::AlignHCenter);
	main->addLayout(m_bottomLayout);

	m_pages = new QStackedWidget();
	m_pages->addWidget(m_main);
	m_devicePage = new DevicePage(m_mainWindow);
	connect(m_devicePage, SIGNAL(busyChanged(bool)), this, SLOT(deviceBusy(bool)));
	m_pages->addWidget(m_devicePage);
	m_settingsPage = new SettingsPage(m_mainWindow);
	connect(m_settingsPage, &SettingsPage::deviceRequested, this, &LoggedInWidget::showDevicePage);
	connect(m_settingsPage, SIGNAL(listSpacingChanged(bool)), this, SLOT(listSpacingChanged(bool)));
	m_pages->addWidget(m_settingsPage);
	m_pages->setCurrentWidget(m_main);

	QHBoxLayout *top = new QHBoxLayout(this);
	top->setContentsMargins(0, 0, 0, 0);
	top->setSpacing(0);
	top->addWidget(m_sidebar);
	top->addSpacing(1);
	top->addWidget(m_pages, 1);

	m_grip = new SidebarGrip(this);
	connect(m_grip, SIGNAL(dragStarted()), this, SLOT(gripDragStarted()));
	connect(m_grip, SIGNAL(dragged(int)), this, SLOT(gripDragged(int)));
	connect(m_grip, SIGNAL(reset()), this, SLOT(gripReset()));
	connect(m_grip, SIGNAL(stepped(int)), this, SLOT(gripStepped(int)));
	m_grip->raise();
	applySidebarWidth();

	//
	// Keyboard shortcuts. Lock (Ctrl L) and Lock and exit (Ctrl Q) belong
	// to the main window.
	//
	struct { QKeySequence keys; const char *slot; } shortcuts[] = {
		{ QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_C), SLOT(shortcutCopyUsername()) },
		{ QKeySequence(Qt::CTRL | Qt::Key_C), SLOT(shortcutCopyPassword()) },
		{ QKeySequence(Qt::CTRL | Qt::Key_T), SLOT(shortcutTypeLogin()) },
		{ QKeySequence(Qt::CTRL | Qt::Key_O), SLOT(shortcutOpenWebsite()) },
		{ QKeySequence(Qt::CTRL | Qt::Key_F), SLOT(shortcutSearch()) }
	};
	for (auto &s : shortcuts) {
		QShortcut *sc = new QShortcut(s.keys, this);
		sc->setContext(Qt::WindowShortcut);
		connect(sc, SIGNAL(activated()), this, s.slot);
	}

	m_rowStateTimer.setSingleShot(true);
	connect(&m_rowStateTimer, SIGNAL(timeout()), this, SLOT(clearRowState()));
	m_tickTimer.setInterval(1000);
	connect(&m_tickTimer, SIGNAL(timeout()), this, SLOT(tick()));
	m_tickTimer.start();
	m_saveTimer.setSingleShot(true);
	m_saveTimer.setInterval(600);
	connect(&m_saveTimer, SIGNAL(timeout()), this, SLOT(saveViewSettings()));

	setPage(m_activeType, false, QString());
	rebuildSidebar();

	m_main->setEnabled(false);
	m_populating = true;
	m_populatingCantRead = 0;
	m_populatingDamaged = 0;
	m_unreadableIds.clear();
	m_loadingProgress->setMinimum(0);
	m_loadingProgress->setMaximum(1);

	::signetdev_read_all_uids(nullptr, &m_signetdevCmdToken, 1);
}

ButtonWaitWidget *LoggedInWidget::beginButtonWait(QString action, bool longPress)
{
	if (m_buttonWaitWidget == nullptr) {
		m_buttonWaitWidget = new ButtonWaitWidget(action, longPress);
		connect(m_buttonWaitWidget, SIGNAL(timeLeftChanged(int)), this, SLOT(buttonWaitTimeLeft(int)));
		m_bottomLayout->insertWidget(0, m_buttonWaitWidget);
		m_buttonWaitWidget->show();
		if (m_pendingEntry) {
			int rowAction = EntryList::NoAction;
			switch (m_pendingAction) {
			case ACT_COPY_PASSWORD:
				rowAction = EntryList::CopyPassword;
				break;
			case ACT_TYPE_LOGIN:
			case ACT_TYPE_USERNAME:
			case ACT_TYPE_PASSWORD:
				rowAction = EntryList::TypeLogin;
				break;
			case ACT_OPEN:
				if (m_pendingEntry->type != ESDB_TYPE_ACCOUNT && m_pendingEntry->type != ESDB_TYPE_BOOKMARK) {
					rowAction = EntryList::Open;
				}
				break;
			default:
				break;
			}
			if (rowAction != EntryList::NoAction) {
				setRowState(m_pendingEntry, rowAction, EntryList::Waiting);
			}
		}
	}
	return m_buttonWaitWidget;
}

void LoggedInWidget::endButtonWait()
{
	if (m_buttonWaitWidget != nullptr) {
		m_bottomLayout->removeWidget(m_buttonWaitWidget);
		m_buttonWaitWidget->hide();
		m_buttonWaitWidget->deleteLater();
		m_buttonWaitWidget = nullptr;
	}
	if (m_rowState == EntryList::Waiting) {
		clearRowState();
	}
}

void LoggedInWidget::buttonWaitTimeLeft(int seconds)
{
	m_list->setWaitLeft(seconds / 10.0);
}

void LoggedInWidget::signetdevReadAllUIdsResp(signetdevCmdRespInfo info, int uid, QByteArray data, QByteArray mask)
{
	if (info.token != m_signetdevCmdToken) {
		return;
	}
	bool do_abort = false;
	int code = info.resp_code;

	switch (code) {
	case OKAY:
	case ID_INVALID:
	case BUTTON_PRESS_CANCELED:
	case BUTTON_PRESS_TIMEOUT:
	case SIGNET_ERROR_DISCONNECT:
	case SIGNET_ERROR_QUIT:
		break;
	default:
		do_abort = true;
		return;
	}

	if (code == OKAY && uid != -1) {
		block *b = new block();
		b->data = data;
		b->mask = mask;
		getEntryDone(uid, code, b, false);
	}

	if (m_loadingProgress->maximum() == 1) {
		m_loadingProgress->setMinimum(0);
		m_loadingProgress->setMaximum(info.messages_remaining);
	}
	m_loadingProgress->setValue(m_loadingProgress->maximum() - info.messages_remaining);
	if (!info.messages_remaining) {
		if (m_populatingCantRead) {
			int n = m_populatingCantRead;
			SignetApplication::messageBox(QMessageBox::Warning, "Some entries can\u2019t be opened",
				n == 1 ? QString("1 entry can\u2019t be opened") :
					 QString("%1 entries can\u2019t be opened").arg(n),
				"A newer version of the Signet app wrote them. They\u2019re kept on your Signet as they "
				"are; update this app to open them.",
				this);
		}
		if (m_populatingDamaged) {
			int n = m_populatingDamaged;
			SignetApplication::messageBox(QMessageBox::Warning, "Some entries are damaged",
				n == 1 ? QString("1 entry couldn\u2019t be read") :
					 QString("%1 entries couldn\u2019t be read").arg(n),
				"Their data on the Signet seems to be damaged. They were left on the Signet as they are.",
				this);
		}
		m_populatingCantRead = 0;
		m_populatingDamaged = 0;
		m_populating = false;
		for (auto entry : m_entries) {
			int index = entryToIndex(entry);
			if (index >= 0) {
				m_typeData.at(index)->entries->insert(entry->id, entry);
			} else {
				//TODO
			}
		}
		// Forget pins of entries that are no longer on this Signet.
		QSet<int> pins;
		for (int id : m_pins) {
			if (m_entries.contains(id)) {
				pins.insert(id);
			}
		}
		m_pins = pins;
		m_main->setEnabled(true);
		rebuildSidebar();
		updateHeader();
		refreshList(true);
		emit enterDeviceState(SignetApplication::STATE_LOGGED_IN);
		m_signetdevCmdToken = -1;
	}

	if (do_abort) {
		abort();
	}
}

// How long an opened password stays in memory after it was read from the
// device. Every action that needs it (copy, type, open) reads it again from
// the device, so clearing it doesn't change what the user sees.
static const int clearSecretsSeconds = 60;

void LoggedInWidget::secretsInMemory()
{
	m_clearSecretsTimer.start(clearSecretsSeconds * 1000);
}

void LoggedInWidget::clearSecrets()
{
	// Wait if something may still be using an opened entry: a device task
	// in progress, a button prompt, a question box on screen or a
	// password shown in the list.
	if (m_idTask != ID_TASK_NONE || m_buttonWaitWidget || QApplication::activeModalWidget() || m_revealEntry) {
		m_clearSecretsTimer.start(10 * 1000);
		return;
	}
	for (esdbEntry *entry : m_entries) {
		if (entry) {
			entry->clearSecrets();
		}
	}
}

LoggedInWidget::~LoggedInWidget()
{
	m_revealPassword.fill(QChar(0));
	m_revealPassword.clear();
	for (esdbEntry *entry : m_entries) {
		if (entry) {
			entry->clearSecrets();
		}
	}
	if (m_accounts)
		delete m_accounts;
}

void LoggedInWidget::open()
{
	m_search->lineEdit()->setFocus();
}

void LoggedInWidget::signetDevEvent(int code)
{
	switch (code) {
	case 1: //TODO: fix magic number
		open();
		break;
	}
}

bool LoggedInWidget::beginIDTask(int id, enum ID_TASK task, int intent, EsdbActionBar *bar)
{
	if (m_idTask == ID_TASK_NONE) {
		m_id = id;
		m_idTask = task;
		m_taskIntent = intent;
		m_taskActionBar = bar;
		switch (m_idTask) {
		case ID_TASK_DELETE:
			::signetdev_update_uid(nullptr, &m_signetdevCmdToken, m_id, 0, nullptr, nullptr);
			return true;
		case ID_TASK_READ:
			::signetdev_read_uid(nullptr, &m_signetdevCmdToken, m_id, 0);
			return true;
		default:
			break;
		}
	}
	return false;
}

esdbTypeModule *LoggedInWidget::esdbEntryToModule(esdbEntry *entry)
{
	esdbTypeModule *module = nullptr;

	switch (entry->type) {
	case ESDB_TYPE_ACCOUNT:
		module = m_accounts;
		break;
	case ESDB_TYPE_BOOKMARK:
		module = m_bookmarks;
		break;
	case ESDB_TYPE_GENERIC_TYPE_DESC:
		module = m_genericTypeModule;
		break;
	case ESDB_TYPE_GENERIC: {
		generic *g = static_cast<generic *>(entry);
		if (g->typeId < m_genericModules.size()) {
			module = m_genericModules[g->typeId];
		}
		if (!module) {
			module = m_miscTypeData->module;
		}
	}
	break;
	}
	return module;
}

void LoggedInWidget::entryChanged(int id)
{
	secretsInMemory();
	esdbEntry *entry = m_entries[id];
	if (entry) {
		entryIconCheck(entry);
		refreshList(false);
		rebuildSidebar();
		updateHeader();
	}
}

void LoggedInWidget::signetdevCmdResp(signetdevCmdRespInfo info)
{
	if (info.token != m_signetdevCmdToken) {
		return;
	}
	m_signetdevCmdToken = -1;
	bool do_abort = false;
	int code = info.resp_code;

	switch (code) {
	case OKAY:
	case BUTTON_PRESS_CANCELED:
	case BUTTON_PRESS_TIMEOUT:
	case SIGNET_ERROR_DISCONNECT:
	case SIGNET_ERROR_QUIT:
		break;
	default:
		do_abort = true;
		return;
	}

	switch (info.cmd) {
	case SIGNETDEV_CMD_TYPE:
		break;
	case SIGNETDEV_CMD_UPDATE_UID: {
		if (m_idTask == ID_TASK_DELETE) {
			EsdbActionBar *bar = m_taskActionBar ? m_taskActionBar : getActiveActionBar();
			enum ID_TASK task = m_idTask;
			m_idTask = ID_TASK_NONE;
			bar->idTaskComplete(false, m_id, nullptr, task, m_taskIntent);
			auto iter = m_entries.find(m_id);
			if (code == OKAY && iter != m_entries.end() && *iter) {
				esdbEntry *deleted = *iter;
				QString name = deleted->getTitle();
				if (deleted->type == ESDB_TYPE_GENERIC_TYPE_DESC) {
					genericTypeDesc *e = static_cast<genericTypeDesc *>(deleted);
					for (auto typeIter = m_typeData.begin(); typeIter != m_typeData.end(); typeIter++) {
						struct typeData *d = (*typeIter);
						if (d->module->name() == e->name && d != m_genericTypeData) {
							for (auto it = d->entries->constBegin(); it != d->entries->constEnd(); ++it) {
								m_miscTypeData->entries->insert(it.key(), it.value());
							}
							if (e->typeId < m_genericModules.size()) {
								m_genericModules[e->typeId] = nullptr;
							}
							if (m_activeType == d) {
								m_activeType = m_genericTypeData;
							}
							delete d;
							m_typeData.erase(typeIter);
							break;
						}
					}
				}
				forgetEntry(deleted);
				m_entries.erase(iter);
				for (typeData *t : m_typeData) {
					t->entries->remove(m_id);
				}
				rebuildSidebar();
				refreshList(false);
				updateHeader();
				showToast(ToastCard::Check, "Deleted " + name, "It was erased from your Signet.");
			}
		}
	}
	break;
	default:
		break;
	}

	if (do_abort) {
		abort();
	}
}

void LoggedInWidget::signetdevReadUIdResp(signetdevCmdRespInfo info, QByteArray data, QByteArray mask)
{
	if (info.token != m_signetdevCmdToken) {
		return;
	}
	m_signetdevCmdToken = -1;
	int code = info.resp_code;
	block *b = new block();
	b->data = data;
	b->mask = mask;
	getEntryDone(m_id, code, b, true);
}

void LoggedInWidget::getSelectedAccountRect(QRect &r)
{
	r = m_list->rowGlobalRect(m_list->selectedEntry());
}

void LoggedInWidget::selectEntry(esdbEntry *entry)
{
	// The action bars clear the selection before they delete an entry;
	// the row stays selected until it is gone, so you can see which one.
	if (entry) {
		m_list->setSelectedEntry(entry);
	}
}

EsdbActionBar *LoggedInWidget::getActiveActionBar()
{
	return m_activeType->actionBar;
}

int LoggedInWidget::entryToIndex(esdbEntry *entry)
{
	esdbTypeModule *module = esdbEntryToModule(entry);
	if (module) {
		for (int i = 0; i < m_typeData.size(); i++) {
			if (m_typeData.at(i)->module == module) {
				return i;
			}
		}
	}
	return -1;
}

const QMap<int, esdbEntry *> *LoggedInWidget::entryToEntryMap(esdbEntry *entry)
{
	int index = entryToIndex(entry);
	return m_typeData[index]->entries;
}

const QMap<int, esdbEntry *> *LoggedInWidget::typeNameToEntryMap(QString name)
{
	for (auto td : m_typeData) {
		if (td->module->name() == name) {
			return td->entries;
		}
	}
	return nullptr;
}

EsdbActionBar *LoggedInWidget::getActionBarByEntry(esdbEntry *entry)
{
	EsdbActionBar *bar = nullptr;
	int index = entryToIndex(entry);
	if (index >= 0) {
		bar = m_typeData.at(index)->actionBar;
	}
	return bar;
}

esdbTypeModule *LoggedInWidget::getTypeModule(enum esdbTypes type)
{
	esdbTypeModule *module = nullptr;
	switch (type) {
	case ESDB_TYPE_GENERIC: {
		module = m_miscTypeData->module;
	}
	break;
	case ESDB_TYPE_GENERIC_TYPE_DESC:
		module = m_genericTypeModule;
		break;
	case ESDB_TYPE_ACCOUNT:
		module = m_accounts;
		break;
	case ESDB_TYPE_BOOKMARK:
		module = m_bookmarks;
		break;
	default:
		break;
	}
	return module;
}

esdbEntry *LoggedInWidget::findEntry(QString type, QString name) const
{
	for (auto t : m_typeData) {
		if (t->module->name() == type) {
			QMap<int, esdbEntry *>::const_iterator iter;
			for (iter = t->entries->cbegin(); iter != t->entries->cend(); iter++) {
				if (iter.value()->getFullTitle() == name) {
					return iter.value();
				}
			}
		}
	}
	return nullptr;
}

QList<esdbTypeModule *> LoggedInWidget::getTypeModules()
{
	QList<esdbTypeModule *> modules;
	for (auto t : m_typeData) {
		modules.append(t->module);
	}
	return modules;
}

void LoggedInWidget::getEntryDone(int id, int code, block *blk, bool task)
{
	esdbEntry *entry = nullptr;
	enum ID_TASK idTask  = m_idTask;
	m_idTask = ID_TASK_NONE;

	int exists = m_entries.count(id);

	EsdbActionBar *bar = nullptr;

	if (exists && task) {
		entry = m_entries[id];
		bar = m_taskActionBar;
	}

	if (code != OKAY && code != ID_INVALID && code != BUTTON_PRESS_CANCELED && code != BUTTON_PRESS_TIMEOUT) {
		if (code != SIGNET_ERROR_DISCONNECT && code != SIGNET_ERROR_QUIT) {
			emit abort();
		}
		if (bar)
			bar->idTaskComplete(true, id, nullptr, idTask, m_taskIntent);
		return;
	}

	if (blk && code == OKAY) {
		esdbEntry_1 tmp(id);
		tmp.fromBlock(blk);
		esdbTypeModule *module = nullptr;
		bool damaged = blk->readError;
		if (!damaged) {
			module = getTypeModule(static_cast<enum esdbTypes>(tmp.type));
		}
		if (module) {
			esdbEntry *prev = entry;
			if (prev) {
				// Check the data decodes cleanly before decoding it into the
				// existing entry, so a damaged entry can't half-overwrite it.
				esdbEntry *probe = module->decodeEntry(id, tmp.revision, nullptr, blk);
				bool decodable = (probe != nullptr);
				damaged = blk->readError;
				delete probe;
				entry = decodable ? module->decodeEntry(id, tmp.revision, prev, blk) : nullptr;
			} else {
				entry = module->decodeEntry(id, tmp.revision, nullptr, blk);
				damaged = blk->readError;
			}
			if (entry) {
				if (bar) {
					bar->idTaskComplete(false, id, entry, idTask, m_taskIntent);
				} else {
					if (entry->type == ESDB_TYPE_GENERIC_TYPE_DESC) {
						genericTypeDesc *genericTypeDesc_ = static_cast<genericTypeDesc *>(entry);
						addGenericType(genericTypeDesc_);
					}
				}
			} else if (m_populating) {
				if (damaged) {
					m_populatingDamaged++;
				} else {
					m_populatingCantRead++;
				}
			}
		} else if (damaged && m_populating) {
			m_populatingDamaged++;
		}
		if (!entry) {
			if (bar) {
				// Let the action bar finish its task instead of waiting forever.
				bar->idTaskComplete(true, id, nullptr, idTask, m_taskIntent);
			}
			if (!exists) {
				m_unreadableIds.insert(id);
			}
		}
	}

	if (entry && !m_populating) {
		secretsInMemory();
	}
	if (entry) {
		if (!exists) {
			entryIconCheck(entry);
			m_entries[id] = entry;
			if (!m_populating) {
				int index = entryToIndex(entry);
				if (index >= 0) {
					m_typeData.at(index)->entries->insert(id, entry);
					rebuildSidebar();
					refreshList(false);
					updateHeader();
				}
			}
		}
	}
	if (blk)
		delete blk;
}

int LoggedInWidget::getUnusedTypeId()
{
	QSet<int> reserved;
	return getUnusedTypeId(reserved);
}

int LoggedInWidget::getUnusedTypeId(const QSet<int> &reserved)
{
	int match[MAX_UID+1];
	for (int i = 0; i <= MAX_UID; i++) {
		match[i] = 0;
	}
	match[0] = 1;
	for (auto r : reserved) {
		match[r] = 1;
	}
	for (esdbEntry *entry : m_entries) {
		int typeIdx = -1;
		if (entry->type == ESDB_TYPE_GENERIC) {
			generic *g = static_cast<generic *>(entry);
			typeIdx = g->typeId;
		} else if (entry->type == ESDB_TYPE_GENERIC_TYPE_DESC) {
			genericTypeDesc *gt = static_cast<genericTypeDesc *>(entry);
			typeIdx = gt->typeId;
		}
		if (typeIdx >= 0) {
			match[typeIdx] = 1;
		}
	}
	for (int i = 0; i < (MAX_UID+1); i++) {
		if (!match[i])
			return i;
	}
	return generic::invalidTypeId;
}

int LoggedInWidget::getUnusedId()
{
	QSet<int> reserved;
	return getUnusedId(reserved);
}

int LoggedInWidget::getUnusedId(const QSet<int> &reserved)
{
	int entriesValid[MAX_UID+1];
	//TODO: optimize this
	for (int i = MIN_UID; i <= MAX_UID; i++) {
		entriesValid[i] = 0;
	}
	for (auto r : reserved) {
		entriesValid[r] = 1;
	}
	for (auto r : m_unreadableIds) {
		if (r >= MIN_UID && r <= MAX_UID) {
			entriesValid[r] = 1;
		}
	}
	for (auto entry : m_entries) {
		entriesValid[entry->id] = 1;
	}
	int id = -1;
	for (id = MIN_UID; id <= MAX_UID; id++) {
		if (!entriesValid[id])
			break;
	}
	if (id > MAX_UID) {
		return -1;
	} else {
		return id;
	}
}


void LoggedInWidget::newEntryUI()
{
	if (busy()) {
		return;
	}
	int id = getUnusedId();
	if (id < 0) {
		SignetApplication::messageBox(QMessageBox::Warning, "New entry", "Your Signet is full",
			"There\u2019s no room for another entry. Delete one you don\u2019t need, then try again.",
			this);
		return;
	}
	// With nothing matching the search, the search text becomes the name.
	QString entryName;
	if (!m_list->selectedEntry()) {
		entryName = m_search->lineEdit()->text().trimmed();
	}
	getActiveActionBar()->newInstanceUI(id, entryName);
}

void LoggedInWidget::finishTask()
{
	m_idTask = ID_TASK_NONE;
	// Someone using the list from the keyboard stays on their row.
	if (isVisible() && !QApplication::activeModalWidget() && !m_list->hasFocus()) {
		m_search->lineEdit()->setFocus();
	}
}

// Called when an icon pack was imported or removed in Settings.
void LoggedInWidget::reloadIcons()
{
	m_iconProvider.reload();
	for (esdbEntry *entry : m_entries) {
		if (entry) {
			entryIconCheck(entry);
		}
	}
	m_list->viewport()->update();
}

void LoggedInWidget::entryIconCheck(esdbEntry *entry)
{
	QIcon icon = m_iconProvider.iconFor(entry->getTitle(), entry->getUrl());
	if (icon.isNull()) {
		entry->setIcon(m_genericIcon);
	} else {
		entry->setIcon(icon);
	}
}

void LoggedInWidget::addGenericType(genericTypeDesc *genericTypeDesc)
{
	typeData *d = new typeData(new esdbGenericModule(genericTypeDesc));
	d->actionBar = new GenericActionBar(this, d->module, genericTypeDesc, m_writeEnabled, m_typeEnabled);
	d->actionBar->hide();
	connect(d->actionBar, SIGNAL(background()), this, SIGNAL(background()));
	connect(d->actionBar, SIGNAL(abort()), this, SIGNAL(abort()));
	m_typeData.push_back(d);
	if (m_genericModules.size() <= genericTypeDesc->typeId) {
		m_genericModules.resize(genericTypeDesc->typeId + 1, nullptr);
	}
	m_genericModules[genericTypeDesc->typeId] = static_cast<esdbGenericModule *>(d->module);
}

void LoggedInWidget::entryCreated(QString typeName, esdbEntry *entry)
{
	if (entry) {
		secretsInMemory();
		entryIconCheck(entry);
		m_entries[entry->id] = entry;
		bool onThisPage = false;
		for (auto t : m_typeData) {
			if (t->module->name() == typeName) {
				t->entries->insert(entry->id, entry);
				onThisPage = (t == m_activeType);
			}
		}
		if (entry->type == ESDB_TYPE_GENERIC_TYPE_DESC) {
			genericTypeDesc *genericTypeDesc_ = static_cast<genericTypeDesc *>(entry);
			addGenericType(genericTypeDesc_);
		}
		if (onThisPage) {
			// Show the new entry: leave its folder or the search if it
			// isn't in them.
			if (m_folderActive && entry->getPath() != m_folder) {
				m_folderActive = false;
				m_folder.clear();
				updateHeader();
			}
			if (matchScore(entry, m_search->lineEdit()->text().trimmed()) <= 0) {
				m_search->lineEdit()->clear();
			}
		}
		rebuildSidebar();
		refreshList(false);
		updateHeader();
		if (onThisPage) {
			m_list->setSelectedEntry(entry);
		}
	}
}

//
// The new look
//

void LoggedInWidget::paintEvent(QPaintEvent *event)
{
	Q_UNUSED(event);
	QPainter p(this);
	p.fillRect(rect(), Theme::colors().window);
}

void LoggedInWidget::showEvent(QShowEvent *event)
{
	QWidget::showEvent(event);
	m_search->lineEdit()->setFocus();
}

void LoggedInWidget::resizeEvent(QResizeEvent *event)
{
	QWidget::resizeEvent(event);
	applySidebarWidth();
}

bool LoggedInWidget::busy() const
{
	return m_buttonWaitWidget || m_idTask != ID_TASK_NONE;
}

bool LoggedInWidget::isAccountsPage() const
{
	return m_activeType && m_activeType->module == m_accounts;
}

bool LoggedInWidget::isTypesPage() const
{
	return m_activeType == m_genericTypeData;
}

QString LoggedInWidget::pageKey() const
{
	return "type:" + m_activeType->module->name();
}

LoggedInWidget::typeData *LoggedInWidget::typeDataByName(const QString &name) const
{
	for (typeData *t : m_typeData) {
		if (t->module->name() == name) {
			return t;
		}
	}
	return nullptr;
}

QString LoggedInWidget::typeLabel(typeData *t) const
{
	if (t == m_genericTypeData) {
		return "Entry types";
	}
	return t->module->name();
}

QString LoggedInWidget::itemWord(typeData *t, int count) const
{
	bool one = (count == 1);
	if (t->module == m_accounts) {
		return one ? "account" : "accounts";
	} else if (t->module == m_bookmarks) {
		return one ? "bookmark" : "bookmarks";
	} else if (t == m_genericTypeData) {
		return one ? "entry type" : "entry types";
	}
	return one ? "entry" : "entries";
}

void LoggedInWidget::rebuildSidebar()
{
	QList<Sidebar::Item> items;
	typeData *accounts = m_typeData.at(0);
	items.append(Sidebar::Item("type:" + m_accounts->name(), "Accounts", "user", accounts->entries->size()));

	// The folders of the accounts, with how many accounts each has.
	QMap<QString, int> folders;
	for (esdbEntry *e : *accounts->entries) {
		QString path = e->getPath();
		if (!path.isEmpty()) {
			folders[path]++;
		}
	}
	QStringList names = folders.keys();
	std::sort(names.begin(), names.end(), [](const QString &a, const QString &b) {
		return QString::localeAwareCompare(a.toLower(), b.toLower()) < 0;
	});
	for (const QString &name : names) {
		items.append(Sidebar::Item("folder:" + name, name, "folder", folders.value(name), SidebarItem::Folder));
	}
	if (m_folderActive && !folders.contains(m_folder)) {
		// The folder is gone (its last account moved or was deleted).
		m_folderActive = false;
		m_folder.clear();
		updateHeader();
		refreshList(false);
	}

	for (typeData *t : m_typeData) {
		if (t == accounts || t == m_genericTypeData) {
			continue;
		}
		if (t == m_miscTypeData && t->entries->isEmpty() && m_activeType != t) {
			continue;
		}
		QString icon = (t->module == m_bookmarks) ? "bookmark" : "note";
		items.append(Sidebar::Item("type:" + t->module->name(), typeLabel(t), icon, t->entries->size()));
	}
	items.append(Sidebar::Item("type:" + m_genericTypeModule->name(), "Entry types", "types", -1, SidebarItem::Faint));
	m_sidebar->setVaultItems(items);
	if (devicePageShown()) {
		m_sidebar->setActive("device");
	} else if (settingsPageShown()) {
		m_sidebar->setActive("settings");
	} else if (m_folderActive) {
		m_sidebar->setActive("folder:" + m_folder, pageKey());
	} else {
		m_sidebar->setActive(pageKey());
	}
}

void LoggedInWidget::sidebarActivated(const QString &key)
{
	if (key == "device") {
		showDevicePage();
	} else if (key == "settings") {
		showSettingsPage();
	} else if (key == "about") {
		emit aboutRequested();
	} else if (key.startsWith("folder:")) {
		setPage(m_typeData.at(0), true, key.mid(7));
	} else if (key.startsWith("type:")) {
		typeData *t = typeDataByName(key.mid(5));
		if (t) {
			setPage(t, false, QString());
		}
	}
}

void LoggedInWidget::setPage(typeData *t, bool folderActive, const QString &folder)
{
	bool samePage = (t == m_activeType && folderActive == m_folderActive && folder == m_folder);
	m_activeType = t;
	m_folderActive = folderActive && t->module == m_accounts;
	m_folder = m_folderActive ? folder : QString();
	if (!listShown()) {
		m_pages->setCurrentWidget(m_main);
		samePage = false;
	}
	if (!samePage) {
		m_search->lineEdit()->clear();
		hideReveal();
	}
	if (m_folderActive) {
		m_sidebar->setActive("folder:" + m_folder, pageKey());
	} else {
		m_sidebar->setActive(pageKey());
	}
	updateHeader();
	updateShortcutBar();
	refreshList(!samePage);
	m_search->lineEdit()->setFocus();
}

void LoggedInWidget::updateHeader()
{
	typeData *t = m_activeType;
	int count = 0;
	if (m_folderActive) {
		for (esdbEntry *e : *t->entries) {
			if (e->getPath() == m_folder) {
				count++;
			}
		}
	} else {
		count = t->entries->size();
	}
	QString word = itemWord(t, count);
	if (m_folderActive) {
		m_titleLabel->setText(m_folder);
		m_countLabel->setText(QString::number(count) + " " + word + " in this folder");
		m_search->setPlaceholder("Search in " + m_folder);
	} else {
		m_titleLabel->setText(typeLabel(t));
		if (t->module == m_accounts || t->module == m_bookmarks) {
			m_countLabel->setText(QString::number(count) + " " + word + " on your Signet");
		} else {
			m_countLabel->setText(QString::number(count) + " " + word);
		}
		if (t->module == m_accounts) {
			m_search->setPlaceholder("Search names, usernames, websites and folders");
		} else if (t->module == m_bookmarks) {
			m_search->setPlaceholder("Search names, websites and folders");
		} else {
			m_search->setPlaceholder("Search names and folders");
		}
	}
	if (t->module == m_accounts) {
		m_newButton->setText("New account");
	} else if (t->module == m_bookmarks) {
		m_newButton->setText("New bookmark");
	} else if (t == m_genericTypeData) {
		m_newButton->setText("New entry type");
	} else {
		m_newButton->setText("New entry");
	}
	m_sortButton->setText(m_zToA ? "Z to A" : "A to Z");
	// What a screen reader says for the list: "Accounts, 12 accounts on
	// your Signet".
	m_list->setAccessibleName(m_titleLabel->text());
	m_list->setAccessibleDescription(m_countLabel->text());
}

void LoggedInWidget::updateShortcutBar()
{
	QList<QPair<QString, QString> > items;
	auto key = [](QKeyCombination k) {
		return Theme::keyText(QKeySequence(k));
	};
	if (isAccountsPage()) {
		items << qMakePair(key(Qt::CTRL | Qt::SHIFT | Qt::Key_C), QString("Copy username"));
		items << qMakePair(key(Qt::CTRL | Qt::Key_C), QString("Copy password"));
		items << qMakePair(key(Qt::CTRL | Qt::Key_T), QString("Type login"));
		items << qMakePair(key(Qt::CTRL | Qt::Key_O), QString("Open website"));
	} else {
		if (m_activeType->module == m_bookmarks) {
			items << qMakePair(key(Qt::CTRL | Qt::Key_O), QString("Open website"));
		}
		items << qMakePair(key(Qt::CTRL | Qt::Key_F), QString("Search"));
		items << qMakePair(QString("Enter"), QString("More actions"));
	}
	m_shortcutBar->setItems(items);
}

void LoggedInWidget::toggleSort()
{
	m_zToA = !m_zToA;
	updateHeader();
	refreshList(false);
}

// How well an entry matches the search: 0 for no match. A match in the
// name counts more than one in the username, website or folder.
int LoggedInWidget::matchScore(esdbEntry *entry, const QString &query) const
{
	if (query.isEmpty()) {
		return 1;
	}
	int quality = entry->matchQuality(query);
	if (quality > 0) {
		return 100 + quality;
	}
	QStringList fields;
	fields << entry->getPath();
	if (entry->type == ESDB_TYPE_ACCOUNT) {
		account *a = static_cast<account *>(entry);
		fields << a->userName << a->email << a->url;
	} else if (entry->type == ESDB_TYPE_BOOKMARK) {
		fields << entry->getUrl();
	}
	for (const QString &f : fields) {
		if (f.contains(query, Qt::CaseInsensitive)) {
			return 1;
		}
	}
	return 0;
}

void LoggedInWidget::refreshList(bool selectFirst)
{
	typeData *t = m_activeType;
	QString query = m_search->lineEdit()->text().trimmed();
	QList<esdbEntry *> matches;
	QHash<esdbEntry *, int> scores;
	for (esdbEntry *e : *t->entries) {
		if (m_folderActive && e->getPath() != m_folder) {
			continue;
		}
		int score = matchScore(e, query);
		if (score > 0) {
			matches.append(e);
			scores.insert(e, score);
		}
	}
	bool zToA = m_zToA;
	std::sort(matches.begin(), matches.end(), [&](esdbEntry *a, esdbEntry *b) {
		int sa = scores.value(a), sb = scores.value(b);
		if (sa != sb) {
			return sa > sb;
		}
		int c = QString::localeAwareCompare(a->getTitle().toLower(), b->getTitle().toLower());
		if (c == 0) {
			return a->id < b->id;
		}
		return zToA ? c > 0 : c < 0;
	});

	QList<EntryList::Row> rows;
	QList<esdbEntry *> others;
	EntryList::Row header;
	header.header = true;
	QList<EntryList::Row> pinnedRows;
	for (esdbEntry *e : matches) {
		if (m_pins.contains(e->id)) {
			EntryList::Row r;
			r.entry = e;
			pinnedRows.append(r);
		} else {
			others.append(e);
		}
	}
	if (!pinnedRows.isEmpty()) {
		header.pinHeader = true;
		header.label = "Pinned";
		rows.append(header);
		rows.append(pinnedRows);
	}
	if (!others.isEmpty()) {
		header.pinHeader = false;
		if (!query.isEmpty() && pinnedRows.isEmpty()) {
			header.label = "Best matches first";
		} else if (!pinnedRows.isEmpty()) {
			header.label = "Everything else";
		} else {
			header.label = zToA ? "Z to A" : "A to Z";
		}
		rows.append(header);
		for (esdbEntry *e : others) {
			EntryList::Row r;
			r.entry = e;
			rows.append(r);
		}
	}
	m_list->setRows(rows);
	m_list->setShowFolder(!m_folderActive);

	QString word = itemWord(t, 1);
	if (t == m_genericTypeData) {
		word = "entry type";
	}
	if (!query.isEmpty()) {
		QString where = "names and folders";
		if (t->module == m_accounts) {
			where = "names, usernames, websites and folders";
		} else if (t->module == m_bookmarks) {
			where = "names, websites and folders";
		}
		m_list->setEmptyMessage(QString::fromUtf8("Nothing matches \u201c") + query + QString::fromUtf8("\u201d"),
					"Search looks inside " + where + ".",
					"Add it as a new " + word);
	} else if (m_folderActive) {
		m_list->setEmptyMessage("No accounts in this folder yet", "An account goes in a folder when you edit it.", QString());
	} else {
		m_list->setEmptyMessage("No " + itemWord(t, 2) + " yet",
					"Add one, and your Signet keeps it safe.",
					"New " + word);
	}

	if (selectFirst || !m_list->selectedEntry()) {
		m_list->selectFirst();
	}
	m_list->setRevealed(m_revealEntry, m_revealEntry ? revealLine(m_revealPassword, m_revealLeft) : QString());
	if (m_rowStateEntry && !m_list->containsEntry(m_rowStateEntry)) {
		m_list->setActionState(nullptr, EntryList::NoAction, EntryList::Idle);
	}
}

void LoggedInWidget::searchEdited(const QString &text)
{
	refreshList(!text.trimmed().isEmpty());
}

void LoggedInWidget::listSelectionChanged(esdbEntry *entry)
{
	if (entry) {
		EsdbActionBar *bar = getActionBarByEntry(entry);
		if (bar) {
			bar->selectEntry(entry);
		}
	}
}

// A letter typed in the list goes to the end of the search text, as if
// the search box had the focus.
void LoggedInWidget::listTypedForSearch(QKeyEvent *event)
{
	QLineEdit *edit = m_search->lineEdit();
	edit->setFocus(Qt::OtherFocusReason);
	edit->deselect();
	edit->end(false);
	QKeyEvent copy(event->type(), event->key(), event->modifiers(), event->text(), event->isAutoRepeat(), event->count());
	QCoreApplication::sendEvent(edit, &copy);
}

void LoggedInWidget::listBackToSearch()
{
	m_search->lineEdit()->setFocus(Qt::OtherFocusReason);
}

void LoggedInWidget::listActionClicked(esdbEntry *entry, int action)
{
	switch (action) {
	case EntryList::CopyUsername:
		runAction(entry, ACT_COPY_USERNAME);
		break;
	case EntryList::CopyPassword:
		runAction(entry, ACT_COPY_PASSWORD);
		break;
	case EntryList::TypeLogin:
		runAction(entry, ACT_TYPE_LOGIN);
		break;
	case EntryList::OpenWebsite:
		runAction(entry, ACT_OPEN_WEBSITE);
		break;
	case EntryList::Open:
		runAction(entry, ACT_OPEN);
		break;
	case EntryList::More:
		showEntryMenu(entry, m_list->actionGlobalRect(entry, EntryList::More));
		break;
	default:
		break;
	}
}

void LoggedInWidget::listMenuRequested(esdbEntry *entry)
{
	showEntryMenu(entry, m_list->actionGlobalRect(entry, EntryList::More));
}

void LoggedInWidget::showEntryMenu(esdbEntry *entry, const QRect &anchor)
{
	if (!entry) {
		return;
	}
	const Theme::Palette &c = Theme::colors();
	QIcon press = Theme::icon("device", c.textSoft, 14);
	QMenu menu(this);
	menu.setMinimumWidth(Theme::px(270));
	auto add = [&](const QString &text, int action, bool needsPress, const QString &keys = QString()) {
		QAction *a = menu.addAction(keys.isEmpty() ? text : text + "\t" + keys);
		a->setData(action);
		if (needsPress) {
			a->setIcon(press);
		}
		return a;
	};
	auto key = [](QKeyCombination k) {
		return Theme::keyText(QKeySequence(k));
	};
	bool pinned = m_pins.contains(entry->id);
	QString pinText = pinned ? "Unpin from the top" : "Pin to the top";
	switch (entry->type) {
	case ESDB_TYPE_ACCOUNT: {
		account *a = static_cast<account *>(entry);
		if (!a->email.isEmpty() && a->email != a->userName) {
			add("Copy email", ACT_COPY_EMAIL, false);
		}
		if (m_revealEntry == entry) {
			add("Hide password", ACT_HIDE, false);
		} else {
			add("Show password", ACT_REVEAL, true);
		}
		if (m_typeEnabled) {
			add("Type login", ACT_TYPE_LOGIN, true, key(Qt::CTRL | Qt::Key_T));
			add("Type username only", ACT_TYPE_USERNAME, true);
			add("Type password only", ACT_TYPE_PASSWORD, true);
		}
		if (!a->url.trimmed().isEmpty()) {
			add("Open website", ACT_OPEN_WEBSITE, false, key(Qt::CTRL | Qt::Key_O));
		}
		menu.addSeparator();
		add(pinText, ACT_PIN, false);
		add("Edit, with notes and extra fields", ACT_EDIT, true);
		add("Delete", ACT_DELETE, true);
	}
	break;
	case ESDB_TYPE_BOOKMARK:
		if (!entry->getUrl().trimmed().isEmpty()) {
			add("Open website", ACT_OPEN_WEBSITE, false, key(Qt::CTRL | Qt::Key_O));
		}
		menu.addSeparator();
		add(pinText, ACT_PIN, false);
		add("Edit", ACT_EDIT, true);
		add("Delete", ACT_DELETE, true);
		break;
	case ESDB_TYPE_GENERIC_TYPE_DESC:
		add("Edit entry type", ACT_OPEN, true);
		menu.addSeparator();
		add(pinText, ACT_PIN, false);
		add("Delete", ACT_DELETE, true);
		break;
	default:
		add("Open", ACT_OPEN, true);
		menu.addSeparator();
		add(pinText, ACT_PIN, false);
		add("Delete", ACT_DELETE, true);
		break;
	}
	menu.addSeparator();
	QAction *note = menu.addAction(press, "Needs a press of the Signet button");
	note->setEnabled(false);

	// Below the ... button, or above it if there is no room below.
	QSize size = menu.sizeHint();
	QPoint pos(anchor.right() + 1 - size.width(), anchor.bottom() + Theme::px(4));
	QScreen *screen = QGuiApplication::screenAt(anchor.center());
	if (screen) {
		QRect avail = screen->availableGeometry();
		if (pos.y() + size.height() > avail.bottom() && anchor.top() - Theme::px(4) - size.height() >= avail.top()) {
			pos.setY(anchor.top() - Theme::px(4) - size.height());
		}
	}
	m_list->setMenuOpenFor(entry);
	QAction *chosen = menu.exec(pos);
	m_list->setMenuOpenFor(nullptr);
	if (chosen && m_entries.contains(entry->id) && m_entries.value(entry->id) == entry) {
		runAction(entry, chosen->data().toInt());
	}
}

bool LoggedInWidget::invokeBar(esdbEntry *entry, const char *slot)
{
	EsdbActionBar *bar = getActionBarByEntry(entry);
	if (!bar) {
		return false;
	}
	bar->selectEntry(entry);
	return QMetaObject::invokeMethod(bar, slot, Qt::DirectConnection);
}

void LoggedInWidget::runAction(esdbEntry *entry, int action)
{
	if (!entry) {
		return;
	}
	m_list->setSelectedEntry(entry);
	bool isAccount = (entry->type == ESDB_TYPE_ACCOUNT);
	account *acct = isAccount ? static_cast<account *>(entry) : nullptr;

	// These don't need the Signet button.
	switch (action) {
	case ACT_COPY_USERNAME:
		if (acct && !acct->userName.isEmpty()) {
			SafeActions::copySecret(acct->userName);
			m_clipLeft = 0;
			setRowState(entry, EntryList::CopyUsername, EntryList::Done);
			showToast(ToastCard::Check, entry->getTitle() + " username copied",
				  "No button press needed. Paste it, then copy the password.");
		}
		return;
	case ACT_COPY_EMAIL:
		if (acct && !acct->email.isEmpty()) {
			SafeActions::copySecret(acct->email);
			m_clipLeft = 0;
			showToast(ToastCard::Check, entry->getTitle() + " email copied",
				  "No button press was needed for this one.");
		}
		return;
	case ACT_OPEN_WEBSITE: {
		QString url = entry->getUrl().trimmed();
		if (!url.isEmpty() && SafeActions::openWebsite(url, this)) {
			showToast(ToastCard::Opened, "Opened " + EntryList::siteOf(url), "In your web browser.");
		}
		return;
	}
	case ACT_PIN:
		if (m_pins.contains(entry->id)) {
			m_pins.remove(entry->id);
		} else {
			m_pins.insert(entry->id);
		}
		refreshList(false);
		m_list->setSelectedEntry(entry);
		m_saveTimer.start();
		return;
	case ACT_HIDE:
		hideReveal();
		return;
	default:
		break;
	}

	// The rest need the Signet button, and one at a time.
	if (busy()) {
		return;
	}
	const char *slot = nullptr;
	switch (entry->type) {
	case ESDB_TYPE_ACCOUNT:
		switch (action) {
		case ACT_COPY_PASSWORD:
			slot = "copyPassword";
			break;
		case ACT_TYPE_LOGIN:
			slot = "typeAccountUserPassUI";
			break;
		case ACT_TYPE_USERNAME:
			slot = "typeAccountUserUI";
			break;
		case ACT_TYPE_PASSWORD:
			slot = "typeAccountPassUI";
			break;
		case ACT_REVEAL:
			slot = "revealPasswordUI";
			break;
		case ACT_OPEN:
		case ACT_EDIT:
			slot = "openAccountUI";
			break;
		case ACT_DELETE:
			slot = "deleteAccountUI";
			break;
		}
		break;
	case ESDB_TYPE_GENERIC_TYPE_DESC:
		if (action == ACT_OPEN || action == ACT_EDIT) {
			slot = "openEntryUI";
		} else if (action == ACT_DELETE) {
			slot = "deletePressed";
		}
		break;
	default:
		if (action == ACT_OPEN || action == ACT_EDIT) {
			slot = "openEntryUI";
		} else if (action == ACT_DELETE) {
			slot = "deleteEntryUI";
		}
		break;
	}
	if (!slot) {
		return;
	}
	if (action == ACT_REVEAL || action == ACT_DELETE) {
		hideReveal();
	}
	m_pendingEntry = entry;
	m_pendingAction = action;
	invokeBar(entry, slot);
	m_pendingEntry = nullptr;
	m_pendingAction = ACT_NONE;
}

void LoggedInWidget::setRowState(esdbEntry *entry, int action, int state)
{
	m_rowStateEntry = entry;
	m_rowStateAction = action;
	m_rowState = state;
	m_list->setActionState(entry, static_cast<EntryList::Action>(action), static_cast<EntryList::State>(state));
	if (state == EntryList::Done) {
		m_rowStateTimer.start(2600);
	} else {
		m_rowStateTimer.stop();
	}
}

void LoggedInWidget::clearRowState()
{
	m_rowStateTimer.stop();
	m_rowStateEntry = nullptr;
	m_rowStateAction = EntryList::NoAction;
	m_rowState = EntryList::Idle;
	m_list->setActionState(nullptr, EntryList::NoAction, EntryList::Idle);
}

void LoggedInWidget::notifyDone(const QString &title, const QString &text)
{
	if (m_pages->currentWidget() == m_main) {
		showToast(ToastCard::Check, title, text);
		return;
	}
	// The Device and Settings pages have no note area of their own:
	// float one over the bottom of the page.
	if (!m_pageToast) {
		m_pageToast = new ToastCard(m_pages);
	}
	m_pageToast->showNote(ToastCard::Check, title, text, false, 4200);
	int margin = Theme::px(16);
	int w = qMin(m_pages->width() - 2 * margin, m_pageToast->sizeHint().width());
	int h = m_pageToast->sizeHint().height();
	m_pageToast->setGeometry((m_pages->width() - w) / 2, m_pages->height() - h - margin, w, h);
	m_pageToast->raise();
	m_pageToast->show();
}

void LoggedInWidget::showToast(int icon, const QString &title, const QString &text, bool canClear)
{
	m_toastIsClip = canClear;
	m_toast->showNote(static_cast<ToastCard::Icon>(icon), title, text, canClear, canClear ? 0 : 4200);
}

void LoggedInWidget::noteCopied(esdbEntry *entry, bool username, bool password)
{
	if (!password) {
		return;
	}
	if (!username) {
		setRowState(entry, EntryList::CopyPassword, EntryList::Done);
	}
	m_clipLeft = SafeActions::clipboardClearSeconds;
	showToast(ToastCard::Check, username ? "Username and password copied" : "Password copied",
		  "The clipboard clears itself in " + QString::number(m_clipLeft) + " s.", true);
}

void LoggedInWidget::noteTyped(esdbEntry *entry, bool username, bool password)
{
	QString name = entry->getTitle();
	QString title;
	if (username && password) {
		title = "Typed your " + name + " login";
		setRowState(entry, EntryList::TypeLogin, EntryList::Done);
	} else if (username) {
		title = "Typed the " + name + " username";
	} else {
		title = "Typed the " + name + " password";
	}
	showToast(ToastCard::Typed, title, "Into the window you used last.");
}

void LoggedInWidget::noteRevealed(esdbEntry *entry, const QString &password)
{
	hideReveal();
	m_revealEntry = entry;
	m_revealPassword = password;
	m_revealLeft = revealSeconds;
	m_list->setRevealed(entry, revealLine(m_revealPassword, m_revealLeft));
}

void LoggedInWidget::hideReveal()
{
	if (!m_revealEntry) {
		return;
	}
	m_revealEntry = nullptr;
	m_revealPassword.fill(QChar(0));
	m_revealPassword.clear();
	m_list->setRevealed(nullptr, QString());
}

void LoggedInWidget::tick()
{
	if (m_clipLeft > 0) {
		m_clipLeft--;
		if (m_toastIsClip && m_toast->isVisible()) {
			if (m_clipLeft > 0) {
				m_toast->setText("The clipboard clears itself in " + QString::number(m_clipLeft) + " s.");
			} else {
				m_toast->dismiss();
			}
		}
	}
	if (m_revealEntry) {
		m_revealLeft--;
		if (m_revealLeft <= 0) {
			hideReveal();
		} else {
			m_list->setRevealed(m_revealEntry, revealLine(m_revealPassword, m_revealLeft));
		}
	}
}

void LoggedInWidget::clearClipboardNow()
{
	SafeActions::clearClipboard();
	m_clipLeft = 0;
	m_toast->dismiss();
	if (m_rowStateAction == EntryList::CopyPassword || m_rowStateAction == EntryList::CopyUsername) {
		clearRowState();
	}
}

// An entry is gone from the Signet: forget everything about it.
void LoggedInWidget::forgetEntry(esdbEntry *entry)
{
	if (m_pins.remove(entry->id)) {
		m_saveTimer.start();
	}
	if (m_revealEntry == entry) {
		hideReveal();
	}
	if (m_rowStateEntry == entry) {
		clearRowState();
	}
}

//
// Keyboard
//

bool LoggedInWidget::eventFilter(QObject *watched, QEvent *event)
{
	QLineEdit *edit = m_search->lineEdit();
	if (watched == edit) {
		if (event->type() == QEvent::ShortcutOverride) {
			QKeyEvent *ke = static_cast<QKeyEvent *>(event);
			// Ctrl C copies the password unless there is search text to copy.
			if (ke->matches(QKeySequence::Copy) && !edit->hasSelectedText()) {
				event->ignore();
				return true;
			}
		} else if (event->type() == QEvent::KeyPress) {
			QKeyEvent *ke = static_cast<QKeyEvent *>(event);
			switch (ke->key()) {
			case Qt::Key_Down:
				m_list->moveSelection(1);
				return true;
			case Qt::Key_Up:
				m_list->moveSelection(-1);
				return true;
			case Qt::Key_PageDown:
				m_list->moveSelection(6);
				return true;
			case Qt::Key_PageUp:
				m_list->moveSelection(-6);
				return true;
			case Qt::Key_Return:
			case Qt::Key_Enter:
				if (m_list->selectedEntry()) {
					listMenuRequested(m_list->selectedEntry());
				} else if (!edit->text().trimmed().isEmpty()) {
					newEntryUI();
				}
				return true;
			case Qt::Key_Escape:
				if (!edit->text().isEmpty()) {
					edit->clear();
					searchEdited(QString());
					return true;
				}
				break;
			default:
				break;
			}
		}
	}
	return QWidget::eventFilter(watched, event);
}

bool LoggedInWidget::listShown() const
{
	return m_pages->currentWidget() == m_main;
}

bool LoggedInWidget::devicePageShown() const
{
	return m_pages->currentWidget() == m_devicePage;
}

bool LoggedInWidget::settingsPageShown() const
{
	return m_pages->currentWidget() == m_settingsPage;
}

void LoggedInWidget::showListPage()
{
	setPage(m_activeType, m_folderActive, m_folder);
}

void LoggedInWidget::showDevicePage()
{
	hideReveal();
	m_devicePage->setEntryCount(entryCount());
	m_pages->setCurrentWidget(m_devicePage);
	m_sidebar->setActive("device");
	updateShortcutBar();
}

void LoggedInWidget::showSettingsPage(bool backups)
{
	hideReveal();
	m_pages->setCurrentWidget(m_settingsPage);
	m_sidebar->setActive("settings");
	updateShortcutBar();
	if (backups) {
		m_settingsPage->showBackups();
	}
}

void LoggedInWidget::listSpacingChanged(bool compact)
{
	m_list->setCompact(compact);
}

void LoggedInWidget::deviceBusy(bool busy)
{
	// While a backup or export runs, the sidebar waits for it.
	m_sidebar->setEnabled(!busy);
	m_grip->setEnabled(!busy);
}

void LoggedInWidget::shortcutCopyUsername()
{
	if (!listShown()) {
		return;
	}
	runAction(m_list->selectedEntry(), ACT_COPY_USERNAME);
}

void LoggedInWidget::shortcutCopyPassword()
{
	if (!listShown()) {
		return;
	}
	esdbEntry *e = m_list->selectedEntry();
	if (e && e->type == ESDB_TYPE_ACCOUNT) {
		runAction(e, ACT_COPY_PASSWORD);
	}
}

void LoggedInWidget::shortcutTypeLogin()
{
	if (!listShown()) {
		return;
	}
	esdbEntry *e = m_list->selectedEntry();
	if (e && e->type == ESDB_TYPE_ACCOUNT && m_typeEnabled) {
		runAction(e, ACT_TYPE_LOGIN);
	}
}

void LoggedInWidget::shortcutOpenWebsite()
{
	if (!listShown()) {
		return;
	}
	runAction(m_list->selectedEntry(), ACT_OPEN_WEBSITE);
}

void LoggedInWidget::shortcutSearch()
{
	if (!listShown()) {
		if (m_devicePage->isEnabled() && m_sidebar->isEnabled()) {
			showListPage();
		} else {
			return;
		}
	}
	m_search->lineEdit()->setFocus();
	m_search->lineEdit()->selectAll();
}

//
// The sidebar's width
//

void LoggedInWidget::applySidebarWidth()
{
	int stored = qBound(sidebarMinWidth, m_sidebarWidth, sidebarMaxWidth);
	int cap = qBound(sidebarMinWidth, int(width() / Theme::scale()) - mainMinWidth, sidebarMaxWidth);
	m_sidebarShown = qMin(stored, cap);
	m_sidebar->setFixedWidth(Theme::px(m_sidebarShown));
	placeGrip();
}

void LoggedInWidget::placeGrip()
{
	int x = Theme::px(m_sidebarShown);
	int w = Theme::px(9);
	m_grip->setGeometry(x - w / 2, 0, w, height());
	m_grip->raise();
}

void LoggedInWidget::gripDragStarted()
{
	m_dragStartWidth = m_sidebarShown;
}

void LoggedInWidget::gripDragged(int dx)
{
	int cap = qBound(sidebarMinWidth, int(width() / Theme::scale()) - mainMinWidth, sidebarMaxWidth);
	m_sidebarWidth = qBound(sidebarMinWidth, m_dragStartWidth + int(dx / Theme::scale()), cap);
	applySidebarWidth();
	m_saveTimer.start();
}

void LoggedInWidget::gripReset()
{
	m_sidebarWidth = sidebarMinWidth;
	applySidebarWidth();
	m_saveTimer.start();
}

void LoggedInWidget::gripStepped(int direction)
{
	int cap = qBound(sidebarMinWidth, int(width() / Theme::scale()) - mainMinWidth, sidebarMaxWidth);
	m_sidebarWidth = qBound(sidebarMinWidth, m_sidebarShown + direction * 16, cap);
	applySidebarWidth();
	m_saveTimer.start();
}

void LoggedInWidget::loadViewSettings()
{
	localSettings *s = m_mainWindow->getSettings();
	m_sidebarWidth = qBound(sidebarMinWidth, s->sidebarWidth, sidebarMaxWidth);
	m_pins.clear();
	for (int id : s->pinnedEntries) {
		m_pins.insert(id);
	}
}

void LoggedInWidget::saveViewSettings()
{
	localSettings *s = m_mainWindow->getSettings();
	QList<int> pins = m_pins.values();
	std::sort(pins.begin(), pins.end());
	if (s->sidebarWidth == m_sidebarWidth && s->pinnedEntries == pins) {
		return;
	}
	s->sidebarWidth = m_sidebarWidth;
	s->pinnedEntries = pins;
	m_mainWindow->saveSettings();
}

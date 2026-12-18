#include "systemlockwatcher.h"

#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>

// The observers, so they can be removed again.
struct MacLockObservers {
	id screenLocked = nil;
	id sessionResigned = nil;
	id willSleep = nil;
};

void SystemLockWatcher::start(QWidget *window)
{
	Q_UNUSED(window);
	MacLockObservers *o = new MacLockObservers();
	SystemLockWatcher *watcher = this;
	NSOperationQueue *main = [NSOperationQueue mainQueue];

	// Sent when the screen locks (Control-Command-Q, the lock screen
	// after the screen saver, closing the lid with a password set).
	o->screenLocked = [[NSDistributedNotificationCenter defaultCenter]
		addObserverForName:@"com.apple.screenIsLocked" object:nil queue:main
		usingBlock:^(NSNotification *note) {
			(void)note;
			watcher->notify(SystemLockWatcher::ScreenLocked);
		}];

	NSNotificationCenter *workspace = [[NSWorkspace sharedWorkspace] notificationCenter];
	// Another user took over (fast user switching).
	o->sessionResigned = [workspace addObserverForName:NSWorkspaceSessionDidResignActiveNotification
		object:nil queue:main usingBlock:^(NSNotification *note) {
			(void)note;
			watcher->notify(SystemLockWatcher::ScreenLocked);
		}];
	o->willSleep = [workspace addObserverForName:NSWorkspaceWillSleepNotification
		object:nil queue:main usingBlock:^(NSNotification *note) {
			(void)note;
			watcher->notify(SystemLockWatcher::Sleeping);
		}];
	m_platform = o;
}

void SystemLockWatcher::stop()
{
	MacLockObservers *o = static_cast<MacLockObservers *>(m_platform);
	if (!o) {
		return;
	}
	if (o->screenLocked) {
		[[NSDistributedNotificationCenter defaultCenter] removeObserver:o->screenLocked];
	}
	NSNotificationCenter *workspace = [[NSWorkspace sharedWorkspace] notificationCenter];
	if (o->sessionResigned) {
		[workspace removeObserver:o->sessionResigned];
	}
	if (o->willSleep) {
		[workspace removeObserver:o->willSleep];
	}
	delete o;
	m_platform = nullptr;
}

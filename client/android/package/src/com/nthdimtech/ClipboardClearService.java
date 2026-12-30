package com.nthdimtech;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.pm.ServiceInfo;
import android.os.Build;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;

/*
 * Keeps the app running for the few seconds a copied password sits on the
 * clipboard, so SignetClipboard's timer can clear it.
 *
 * Without this, Android (and Samsung's One UI in particular) freezes an
 * app soon after it leaves the screen, which is exactly when you paste the
 * password into another app, and the timer never runs. A foreground
 * service is the standard way to finish a short job like this. Android
 * shows a notification while it runs (if the app may post notifications).
 */
public class ClipboardClearService extends Service {
	private static final String CHANNEL_ID = "signet_clipboard";
	private static final int NOTIFICATION_ID = 1;
	static final String EXTRA_RUN_MS = "runMs";

	private final Handler mHandler = new Handler(Looper.getMainLooper());
	private final Runnable mStop = new Runnable() {
		@Override
		public void run() {
			stopSelf();
		}
	};

	static void start(Context context, int runMs) {
		Intent intent = new Intent(context, ClipboardClearService.class);
		intent.putExtra(EXTRA_RUN_MS, runMs);
		try {
			if (Build.VERSION.SDK_INT >= 26) {
				context.startForegroundService(intent);
			} else {
				context.startService(intent);
			}
		} catch (RuntimeException e) {
			// Not allowed right now (for example the app isn't in front).
			// The clipboard is still cleared when the app next runs.
		}
	}

	private Notification buildNotification(int seconds) {
		Notification.Builder b;
		if (Build.VERSION.SDK_INT >= 26) {
			NotificationManager nm = (NotificationManager) getSystemService(Context.NOTIFICATION_SERVICE);
			NotificationChannel channel = new NotificationChannel(CHANNEL_ID, "Clipboard",
									      NotificationManager.IMPORTANCE_LOW);
			channel.setDescription("Shown while a copied password waits to be cleared");
			nm.createNotificationChannel(channel);
			b = new Notification.Builder(this, CHANNEL_ID);
		} else {
			b = new Notification.Builder(this);
		}
		return b.setSmallIcon(android.R.drawable.ic_lock_lock)
			.setContentTitle("Signet Vibe")
			.setContentText("The copied password will be cleared from the clipboard in " + seconds + " seconds.")
			.setOngoing(true)
			.build();
	}

	@Override
	public int onStartCommand(Intent intent, int flags, int startId) {
		int runMs = intent != null ? intent.getIntExtra(EXTRA_RUN_MS, 30000) : 30000;
		Notification n = buildNotification((runMs + 999) / 1000);
		try {
			if (Build.VERSION.SDK_INT >= 34) {
				startForeground(NOTIFICATION_ID, n, ServiceInfo.FOREGROUND_SERVICE_TYPE_SPECIAL_USE);
			} else {
				startForeground(NOTIFICATION_ID, n);
			}
		} catch (RuntimeException e) {
			stopSelf();
			return START_NOT_STICKY;
		}
		// Stay a little longer than the clipboard timer, then stop.
		mHandler.removeCallbacks(mStop);
		mHandler.postDelayed(mStop, runMs + 2000);
		return START_NOT_STICKY;
	}

	@Override
	public void onDestroy() {
		mHandler.removeCallbacks(mStop);
		super.onDestroy();
	}

	@Override
	public IBinder onBind(Intent intent) {
		return null;
	}
}

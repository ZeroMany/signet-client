package com.nthdimtech;

import android.app.Activity;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Context;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;
import android.os.PersistableBundle;

import org.qtproject.qt5.android.QtNative;

/*
 * The clipboard, for the C++ side (client/android/phonesecurity.cpp).
 *
 * A copied password is marked as sensitive, so Android 13+ doesn't show it
 * in the "copied" preview and keyboards don't offer it as a suggestion.
 * It is cleared again after a while. The timer runs here, on Android's own
 * thread, because Qt pauses the app's C++ side while the app is in the
 * background, which is exactly when you paste the password elsewhere. A
 * short foreground service (ClipboardClearService) stops Android from
 * freezing the app before the timer runs. (Android doesn't let a
 * background app read the clipboard, so it clears whatever is there by
 * then, like other password managers.)
 */
public class SignetClipboard {
	// ClipDescription.EXTRA_IS_SENSITIVE (Android 13+)
	private static final String EXTRA_IS_SENSITIVE = "android.content.extra.IS_SENSITIVE";

	private static final Handler sHandler = new Handler(Looper.getMainLooper());
	// Counts our copies, so an older timer doesn't clear a newer copy.
	private static int sSecretCopy = 0;
	private static boolean sSecretOnClipboard = false;

	private static ClipboardManager manager() {
		Activity activity = QtNative.activity();
		if (activity == null) {
			return null;
		}
		return (ClipboardManager) activity.getSystemService(Context.CLIPBOARD_SERVICE);
	}

	// Runs on Android's main thread.
	private static void clearNow() {
		ClipboardManager cm = manager();
		if (cm == null) {
			return;
		}
		try {
			if (Build.VERSION.SDK_INT >= 28) {
				cm.clearPrimaryClip();
			} else {
				cm.setPrimaryClip(ClipData.newPlainText("", ""));
			}
		} catch (RuntimeException e) {
			// Nothing more we can do
		}
		sSecretOnClipboard = false;
	}

	public static void copy(final String text, final boolean secret, final int clearAfterMs) {
		sHandler.post(new Runnable() {
			@Override
			public void run() {
				ClipboardManager cm = manager();
				if (cm == null) {
					return;
				}
				ClipData clip = ClipData.newPlainText("Signet", text);
				if (secret) {
					PersistableBundle extras = new PersistableBundle();
					extras.putBoolean(EXTRA_IS_SENSITIVE, true);
					clip.getDescription().setExtras(extras);
				}
				cm.setPrimaryClip(clip);
				final int copy = ++sSecretCopy;
				sSecretOnClipboard = secret;
				if (secret && clearAfterMs > 0) {
					Activity activity = QtNative.activity();
					if (activity != null) {
						ClipboardClearService.start(activity, clearAfterMs);
					}
					sHandler.postDelayed(new Runnable() {
						@Override
						public void run() {
							if (copy == sSecretCopy && sSecretOnClipboard) {
								clearNow();
							}
						}
					}, clearAfterMs);
				}
			}
		});
	}

	// Clears the clipboard if it may still hold a password we copied.
	public static void clearSecret() {
		sHandler.post(new Runnable() {
			@Override
			public void run() {
				if (sSecretOnClipboard) {
					clearNow();
				}
			}
		});
	}
}

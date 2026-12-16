package com.nthdimtech;

import android.app.Activity;
import android.nfc.NfcAdapter;
import android.nfc.Tag;
import android.nfc.tech.IsoDep;
import android.os.Bundle;
import android.util.Log;

import java.io.IOException;

import org.qtproject.qt5.android.QtNative;

/*
 * Reaches a YubiKey held against the phone (NFC), so the Signet can stay
 * in the phone's only USB port.
 *
 * This class only carries bytes. The C++ side (client/hwkey/
 * yubikey_android.cpp and yubikeyapdu.cpp) decides what to send, using
 * the same commands as the desktop app's smart-card driver, and calls
 * these methods from a background thread:
 *
 *   start()          switch the phone into "looking for a key" mode
 *   waitForTag(ms)   wait until a key is held to the phone
 *   transceive(cmd)  send one command (APDU) and return the answer
 *   releaseTag()     forget the key, keep looking for the next one
 *   stop()           stop looking
 *
 * While the app is looking, Android doesn't open the YubiKey's web link
 * (its NDEF "OTP" page) when the key is tapped.
 */
public class YubiKeyNfc {
	private static final String TAG = "SIGNET_YUBIKEY_NFC";

	public static final int START_OK = 0;
	public static final int START_NO_NFC = 1;
	public static final int START_NFC_OFF = 2;

	// The YubiKey computes an HMAC in a few milliseconds, but give slow
	// phones plenty of room.
	private static final int TRANSCEIVE_TIMEOUT_MS = 5000;

	private static final Object sLock = new Object();
	private static IsoDep sTag;
	private static boolean sActive;

	private static final NfcAdapter.ReaderCallback sCallback = new NfcAdapter.ReaderCallback() {
		@Override
		public void onTagDiscovered(Tag tag) {
			IsoDep iso = IsoDep.get(tag);
			if (iso == null) {
				Log.d(TAG, "Not a smart card");
				return;
			}
			try {
				iso.connect();
				iso.setTimeout(TRANSCEIVE_TIMEOUT_MS);
			} catch (IOException e) {
				Log.d(TAG, "Couldn't connect: " + e);
				closeQuietly(iso);
				return;
			}
			synchronized (sLock) {
				if (!sActive) {
					closeQuietly(iso);
					return;
				}
				closeTagLocked();
				sTag = iso;
				sLock.notifyAll();
			}
		}
	};

	private static void closeQuietly(IsoDep iso) {
		try {
			iso.close();
		} catch (IOException e) {
			// Already gone
		}
	}

	private static void closeTagLocked() {
		if (sTag != null) {
			closeQuietly(sTag);
			sTag = null;
		}
	}

	// Reader mode can only be switched on from the screen's thread, and only
	// while the app is in front.
	private static void enableReaderMode(final Activity activity, final NfcAdapter nfc) {
		activity.runOnUiThread(new Runnable() {
			@Override
			public void run() {
				synchronized (sLock) {
					if (!sActive) {
						return;
					}
				}
				Bundle options = new Bundle();
				// Check every 250 ms whether the key is still there.
				options.putInt(NfcAdapter.EXTRA_READER_PRESENCE_CHECK_DELAY, 250);
				try {
					nfc.enableReaderMode(activity, sCallback,
							     NfcAdapter.FLAG_READER_NFC_A |
							     NfcAdapter.FLAG_READER_NFC_B |
							     NfcAdapter.FLAG_READER_SKIP_NDEF_CHECK,
							     options);
				} catch (IllegalStateException e) {
					// The app isn't in front. onResume() tries again.
					Log.d(TAG, "Couldn't start reader mode: " + e);
				}
			}
		});
	}

	// Android switches reader mode off when the app leaves the screen.
	// SignetActivity calls this when the app comes back, so a waiting
	// unlock keeps working.
	public static void onResume(Activity activity) {
		synchronized (sLock) {
			if (!sActive) {
				return;
			}
		}
		NfcAdapter nfc = NfcAdapter.getDefaultAdapter(activity);
		if (nfc != null && nfc.isEnabled()) {
			enableReaderMode(activity, nfc);
		}
	}

	// START_OK if NFC is on, START_NO_NFC or START_NFC_OFF, without
	// starting to look for a key. The unlock screen shows a card for the
	// last two.
	public static int state() {
		final Activity activity = QtNative.activity();
		if (activity == null) {
			return START_OK;
		}
		final NfcAdapter nfc = NfcAdapter.getDefaultAdapter(activity);
		if (nfc == null) {
			return START_NO_NFC;
		}
		return nfc.isEnabled() ? START_OK : START_NFC_OFF;
	}

	public static int start() {
		final Activity activity = QtNative.activity();
		if (activity == null) {
			return START_NO_NFC;
		}
		final NfcAdapter nfc = NfcAdapter.getDefaultAdapter(activity);
		if (nfc == null) {
			return START_NO_NFC;
		}
		if (!nfc.isEnabled()) {
			return START_NFC_OFF;
		}
		synchronized (sLock) {
			closeTagLocked();
			sActive = true;
		}
		enableReaderMode(activity, nfc);
		return START_OK;
	}

	public static boolean waitForTag(int ms) {
		synchronized (sLock) {
			if (sTag == null && sActive) {
				try {
					sLock.wait(ms);
				} catch (InterruptedException e) {
					// Treated as "nothing yet"
				}
			}
			return sTag != null;
		}
	}

	public static byte[] transceive(byte[] apdu) {
		IsoDep tag;
		synchronized (sLock) {
			tag = sTag;
		}
		if (tag == null) {
			return null;
		}
		try {
			return tag.transceive(apdu);
		} catch (IOException e) {
			// Most often the key was taken away too soon.
			Log.d(TAG, "Lost the key: " + e);
			return null;
		}
	}

	public static void releaseTag() {
		synchronized (sLock) {
			closeTagLocked();
		}
	}

	public static void stop() {
		synchronized (sLock) {
			sActive = false;
			closeTagLocked();
		}
		final Activity activity = QtNative.activity();
		if (activity == null) {
			return;
		}
		final NfcAdapter nfc = NfcAdapter.getDefaultAdapter(activity);
		if (nfc == null) {
			return;
		}
		activity.runOnUiThread(new Runnable() {
			@Override
			public void run() {
				synchronized (sLock) {
					if (sActive) {
						// A new request started in the meantime.
						return;
					}
				}
				try {
					nfc.disableReaderMode(activity);
				} catch (IllegalStateException e) {
					// The app isn't in front, so reader mode is off anyway.
				}
			}
		});
	}
}

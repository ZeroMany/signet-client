package com.nthdimtech;

import android.app.Activity;
import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.res.Configuration;
import android.hardware.usb.UsbConstants;
import android.hardware.usb.UsbDevice;
import android.hardware.usb.UsbDeviceConnection;
import android.hardware.usb.UsbEndpoint;
import android.hardware.usb.UsbInterface;
import android.hardware.usb.UsbManager;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.provider.Settings;
import android.util.Log;
import android.view.View;
import android.view.Window;
import android.view.WindowInsetsController;
import android.view.WindowManager;

import org.qtproject.qt.android.bindings.QtActivity;

/*
 * The app's main screen. Qt draws everything; this class only adds USB
 * handling. Android apps can't open USB devices directly, so we ask the
 * user for permission, open the Signet here and pass its connection to
 * the C code (client/android/jni/signetactivity.cpp).
 */
public class SignetActivity extends QtActivity {
	private static final String TAG = "SIGNET_ACTIVITY";
	private static final String ACTION_USB_PERMISSION = "com.nthdimtech.SignetClient.USB_PERMISSION";

	// Original Signet
	private static final int SIGNET_VID = 0x5E2A;
	private static final int SIGNET_PID = 0x0001;
	// Signet HC
	private static final int SIGNET_HC_VID = 0x1209;
	private static final int SIGNET_HC_PID = 0xDF11;
	// The Signet HC's command interface is interface number 1
	private static final int SIGNET_HC_HID_INTERFACE = 1;

	// PendingIntent.FLAG_MUTABLE (Android 12+). The system adds the
	// device to the permission reply, so the intent must stay mutable.
	private static final int FLAG_MUTABLE = 0x02000000;

	// The open screen, for the static methods the C++ side calls (Qt 6
	// keeps its own reference to it private).
	private static volatile SignetActivity sCurrent;

	private UsbManager mManager;
	private PendingIntent mPermissionIntent;
	private Handler mHandler;

	private UsbDevice mDevice;
	private UsbDeviceConnection mConnection;
	private UsbInterface mHidInterface;
	private int mFd = -1;

	private static native boolean nativeReady();
	private static native void notifyDeviceAttached(int fd, int inEp, int outEp, boolean hasKeyboard, boolean isHC);
	private static native void notifyDeviceDetached(int fd);
	private static native void nativeScreenOff();

	// When the phone is locked (screen off), lock the Signet too.
	private final BroadcastReceiver mScreenOffReceiver = new BroadcastReceiver() {
		@Override
		public void onReceive(Context context, Intent intent) {
			if (!Intent.ACTION_SCREEN_OFF.equals(intent.getAction())) {
				return;
			}
			try {
				nativeScreenOff();
			} catch (UnsatisfiedLinkError e) {
				// The C++ side hasn't loaded yet: nothing is unlocked.
			}
		}
	};

	// The app's screen, or null while there is none.
	static Activity current() {
		return sCurrent;
	}

	private static boolean isSignet(UsbDevice device) {
		return isOriginal(device) || isHC(device);
	}

	private static boolean isOriginal(UsbDevice device) {
		return device.getVendorId() == SIGNET_VID && device.getProductId() == SIGNET_PID;
	}

	private static boolean isHC(UsbDevice device) {
		return device.getVendorId() == SIGNET_HC_VID && device.getProductId() == SIGNET_HC_PID;
	}

	private final BroadcastReceiver mUsbReceiver = new BroadcastReceiver() {
		@Override
		public void onReceive(Context context, Intent intent) {
			String action = intent.getAction();
			UsbDevice device = (UsbDevice) intent.getParcelableExtra(UsbManager.EXTRA_DEVICE);
			if (device == null || !isSignet(device)) {
				return;
			}
			if (ACTION_USB_PERMISSION.equals(action)) {
				if (intent.getBooleanExtra(UsbManager.EXTRA_PERMISSION_GRANTED, false)) {
					Log.d(TAG, "USB permission granted");
					openDevice(device);
				} else {
					Log.d(TAG, "USB permission denied");
				}
			} else if (UsbManager.ACTION_USB_DEVICE_ATTACHED.equals(action)) {
				Log.d(TAG, "Signet attached");
				useDevice(device);
			} else if (UsbManager.ACTION_USB_DEVICE_DETACHED.equals(action)) {
				Log.d(TAG, "Signet detached");
				if (mDevice != null && mDevice.getDeviceId() == device.getDeviceId()) {
					closeDevice();
				}
			}
		}
	};

	// Android 13+ wants to know whether other apps may send to a receiver.
	// Ours only get Android's own messages (USB, screen off) and our own
	// permission answers, so they are closed to other apps.
	static void registerUsbReceiver(Context context, BroadcastReceiver receiver, IntentFilter filter) {
		if (Build.VERSION.SDK_INT >= 33) {
			context.registerReceiver(receiver, filter, Context.RECEIVER_NOT_EXPORTED);
		} else {
			context.registerReceiver(receiver, filter);
		}
	}

	@Override
	public void onCreate(Bundle savedInstanceState) {
		// Block screenshots, screen recording and the recent-apps picture
		// before anything is drawn. The C++ side lifts this if the user
		// allows screenshots in Settings (setScreenshotsBlocked).
		getWindow().addFlags(WindowManager.LayoutParams.FLAG_SECURE);
		// Set before Qt starts the C++ side, which asks for it at once.
		sCurrent = this;
		super.onCreate(savedInstanceState);
		mHandler = new Handler();
		mManager = (UsbManager) getSystemService(Context.USB_SERVICE);
		int flags = Build.VERSION.SDK_INT >= 31 ? FLAG_MUTABLE : 0;
		Intent permissionIntent = new Intent(ACTION_USB_PERMISSION);
		permissionIntent.setPackage(getPackageName());
		mPermissionIntent = PendingIntent.getBroadcast(this, 0, permissionIntent, flags);
		IntentFilter filter = new IntentFilter();
		filter.addAction(ACTION_USB_PERMISSION);
		filter.addAction(UsbManager.ACTION_USB_DEVICE_ATTACHED);
		filter.addAction(UsbManager.ACTION_USB_DEVICE_DETACHED);
		registerUsbReceiver(this, mUsbReceiver, filter);
		registerUsbReceiver(this, mScreenOffReceiver, new IntentFilter(Intent.ACTION_SCREEN_OFF));
		checkForDevices();
	}

	@Override
	public void onResume() {
		super.onResume();
		YubiKeyNfc.onResume(this);
	}

	@Override
	public void onNewIntent(Intent intent) {
		super.onNewIntent(intent);
		// Plugging in a Signet while the app is open lands here.
		if (intent != null && UsbManager.ACTION_USB_DEVICE_ATTACHED.equals(intent.getAction())) {
			UsbDevice device = (UsbDevice) intent.getParcelableExtra(UsbManager.EXTRA_DEVICE);
			if (device != null && isSignet(device)) {
				useDevice(device);
			}
		}
	}

	@Override
	public void onDestroy() {
		try {
			unregisterReceiver(mUsbReceiver);
		} catch (IllegalArgumentException e) {
			// Not registered
		}
		try {
			unregisterReceiver(mScreenOffReceiver);
		} catch (IllegalArgumentException e) {
			// Not registered
		}
		closeDevice();
		super.onDestroy();
		if (sCurrent == this) {
			sCurrent = null;
		}
	}

	// The phone's dark mode (Android 10 and later), for the System theme.
	// Called from the C++ side (client/android/phoneui.cpp).
	public static boolean isNightMode() {
		Activity activity = current();
		if (activity == null) {
			return true;
		}
		int mode = activity.getResources().getConfiguration().uiMode & Configuration.UI_MODE_NIGHT_MASK;
		return mode != Configuration.UI_MODE_NIGHT_NO;
	}

	// Paints Android's status bar and navigation bar in the app's window
	// color, with dark icons on the light theme.
	public static void setBarColors(final int color, final boolean light) {
		final Activity activity = current();
		if (activity == null) {
			return;
		}
		activity.runOnUiThread(new Runnable() {
			@Override
			public void run() {
				Window window = activity.getWindow();
				View decor = window.getDecorView();
				// From Android 15 the bars are see-through and show the
				// window's own background, so that gets the color too.
				// (Qt keeps the app's screens clear of the bars.)
				decor.setBackgroundColor(color);
				if (Build.VERSION.SDK_INT < 35) {
					setOldBarColors(window, color);
				}
				if (Build.VERSION.SDK_INT >= 30) {
					WindowInsetsController bars = window.getInsetsController();
					if (bars != null) {
						int mask = WindowInsetsController.APPEARANCE_LIGHT_STATUS_BARS |
							WindowInsetsController.APPEARANCE_LIGHT_NAVIGATION_BARS;
						bars.setSystemBarsAppearance(light ? mask : 0, mask);
					}
				} else {
					setOldBarIcons(decor, light);
				}
			}
		});
	}

	// Android 14 and older paint the bars in the color they're given.
	@SuppressWarnings("deprecation")
	private static void setOldBarColors(Window window, int color) {
		window.clearFlags(WindowManager.LayoutParams.FLAG_TRANSLUCENT_STATUS |
				  WindowManager.LayoutParams.FLAG_TRANSLUCENT_NAVIGATION);
		window.addFlags(WindowManager.LayoutParams.FLAG_DRAWS_SYSTEM_BAR_BACKGROUNDS);
		window.setStatusBarColor(color);
		window.setNavigationBarColor(color);
	}

	// Dark or light icons in the bars on Android 9 and 10.
	@SuppressWarnings("deprecation")
	private static void setOldBarIcons(View decor, boolean light) {
		int lightBars = View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR | View.SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR;
		int flags = decor.getSystemUiVisibility();
		decor.setSystemUiVisibility(light ? (flags | lightBars) : (flags & ~lightBars));
	}

	// Turns screenshot blocking on or off (Settings > Block screenshots).
	// With it on, screenshots and screen recordings of the app come out
	// black and the recent-apps list shows a blank card.
	public static void setScreenshotsBlocked(final boolean blocked) {
		final Activity activity = current();
		if (activity == null) {
			return;
		}
		activity.runOnUiThread(new Runnable() {
			@Override
			public void run() {
				Window window = activity.getWindow();
				if (blocked) {
					window.addFlags(WindowManager.LayoutParams.FLAG_SECURE);
				} else {
					window.clearFlags(WindowManager.LayoutParams.FLAG_SECURE);
				}
			}
		});
	}

	// Opens Android's NFC switch: a small panel over the app on Android 10
	// and later, else the NFC settings page.
	public static void openNfcSettings() {
		final Activity activity = current();
		if (activity == null) {
			return;
		}
		activity.runOnUiThread(new Runnable() {
			@Override
			public void run() {
				String[] actions = Build.VERSION.SDK_INT >= 29 ?
					new String[] { "android.settings.panel.action.NFC", Settings.ACTION_NFC_SETTINGS,
						       Settings.ACTION_WIRELESS_SETTINGS } :
					new String[] { Settings.ACTION_NFC_SETTINGS, Settings.ACTION_WIRELESS_SETTINGS };
				for (String action : actions) {
					try {
						activity.startActivity(new Intent(action));
						return;
					} catch (Exception e) {
						Log.d(TAG, "Can't open " + action + ": " + e);
					}
				}
			}
		});
	}

	// Look for a Signet that was plugged in before the app started.
	// Waits until the C side is ready to receive it.
	private void checkForDevices() {
		if (!nativeReadySafe()) {
			mHandler.postDelayed(new Runnable() {
				@Override
				public void run() {
					checkForDevices();
				}
			}, 250);
			return;
		}
		for (UsbDevice device : mManager.getDeviceList().values()) {
			if (isSignet(device)) {
				Log.d(TAG, "Found " + device);
				useDevice(device);
				return;
			}
		}
	}

	private boolean nativeReadySafe() {
		try {
			return nativeReady();
		} catch (UnsatisfiedLinkError e) {
			// The C++ library hasn't loaded yet
			return false;
		}
	}

	private void useDevice(UsbDevice device) {
		if (mDevice != null) {
			return;
		}
		if (mManager.hasPermission(device)) {
			openDevice(device);
		} else {
			Log.d(TAG, "Requesting USB permission");
			mManager.requestPermission(device, mPermissionIntent);
		}
	}

	private void openDevice(final UsbDevice device) {
		if (mDevice != null) {
			return;
		}
		if (!nativeReadySafe()) {
			mHandler.postDelayed(new Runnable() {
				@Override
				public void run() {
					openDevice(device);
				}
			}, 250);
			return;
		}
		boolean hc = isHC(device);
		UsbInterface hidInterface = null;
		UsbEndpoint inEp = null;
		UsbEndpoint outEp = null;
		boolean hasKeyboard = false;

		for (int i = 0; i < device.getInterfaceCount(); i++) {
			UsbInterface intf = device.getInterface(i);
			if (intf.getInterfaceClass() != UsbConstants.USB_CLASS_HID) {
				continue;
			}
			if (intf.getInterfaceProtocol() == 1 && intf.getInterfaceSubclass() == 1) {
				hasKeyboard = true;
				continue;
			}
			if (hidInterface != null || intf.getInterfaceProtocol() != 0) {
				continue;
			}
			if (hc && intf.getId() != SIGNET_HC_HID_INTERFACE) {
				continue;
			}
			UsbEndpoint in = null;
			UsbEndpoint out = null;
			for (int j = 0; j < intf.getEndpointCount(); j++) {
				UsbEndpoint ep = intf.getEndpoint(j);
				if (ep.getDirection() == UsbConstants.USB_DIR_OUT) {
					out = ep;
				} else {
					in = ep;
				}
			}
			if (in != null && out != null) {
				hidInterface = intf;
				inEp = in;
				outEp = out;
			}
		}
		if (hidInterface == null) {
			Log.d(TAG, "No Signet command interface found");
			return;
		}
		UsbDeviceConnection connection = mManager.openDevice(device);
		if (connection == null) {
			Log.d(TAG, "Couldn't open device");
			return;
		}
		if (!connection.claimInterface(hidInterface, true)) {
			Log.d(TAG, "Couldn't claim interface");
			connection.close();
			return;
		}
		mDevice = device;
		mConnection = connection;
		mHidInterface = hidInterface;
		mFd = connection.getFileDescriptor();
		Log.d(TAG, "Opened " + (hc ? "Signet HC" : "Signet") + ", fd " + mFd);
		notifyDeviceAttached(mFd, inEp.getEndpointNumber(), outEp.getEndpointNumber(), hasKeyboard, hc);
	}

	private void closeDevice() {
		if (mDevice == null) {
			return;
		}
		if (nativeReadySafe()) {
			notifyDeviceDetached(mFd);
		}
		if (mConnection != null) {
			mConnection.releaseInterface(mHidInterface);
			mConnection.close();
		}
		mDevice = null;
		mConnection = null;
		mHidInterface = null;
		mFd = -1;
	}
}

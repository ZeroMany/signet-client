package com.nthdimtech;

import android.app.Activity;
import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.hardware.usb.UsbConstants;
import android.hardware.usb.UsbDevice;
import android.hardware.usb.UsbDeviceConnection;
import android.hardware.usb.UsbInterface;
import android.hardware.usb.UsbManager;
import android.os.Build;
import android.util.Log;

import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;

import org.qtproject.qt5.android.QtNative;

/*
 * Reaches a YubiKey plugged in over USB, for phones or USB hubs where the
 * Signet and the YubiKey are both plugged in at once. NFC (YubiKeyNfc)
 * is the main way; this is the fallback.
 *
 * It opens the YubiKey's keyboard ("OTP") interface and passes 8-byte
 * HID feature reports, exactly like the desktop app does. The command
 * framing is done by the shared C++ code (client/hwkey/yubikeyhid.cpp).
 * Called from a background thread, never the screen's thread.
 */
public class YubiKeyUsb {
	private static final String TAG = "SIGNET_YUBIKEY_USB";
	private static final String ACTION_PERMISSION = "com.nthdimtech.SignetClient.YUBIKEY_PERMISSION";
	private static final int YUBICO_VID = 0x1050;
	private static final int FLAG_MUTABLE = 0x02000000; // PendingIntent.FLAG_MUTABLE, Android 12+

	public static final int OPEN_OK = 0;
	public static final int OPEN_NO_KEY = 1;
	public static final int OPEN_DENIED = 2;

	// HID class requests
	private static final int HID_GET_REPORT = 0x01;
	private static final int HID_SET_REPORT = 0x09;
	private static final int FEATURE_REPORT = 0x0300; // report type 3 (feature), report ID 0
	private static final int TIMEOUT_MS = 1000;

	private static final Object sLock = new Object();
	private static UsbDeviceConnection sConnection;
	private static UsbInterface sInterface;

	private static UsbInterface otpInterface(UsbDevice device) {
		for (int i = 0; i < device.getInterfaceCount(); i++) {
			UsbInterface intf = device.getInterface(i);
			// The keyboard interface: HID, boot subclass, keyboard protocol.
			if (intf.getInterfaceClass() == UsbConstants.USB_CLASS_HID &&
			    intf.getInterfaceSubclass() == 1 && intf.getInterfaceProtocol() == 1) {
				return intf;
			}
		}
		return null;
	}

	private static boolean askPermission(Context context, UsbManager manager, UsbDevice device) {
		final CountDownLatch answered = new CountDownLatch(1);
		final boolean[] granted = new boolean[1];
		BroadcastReceiver receiver = new BroadcastReceiver() {
			@Override
			public void onReceive(Context c, Intent intent) {
				granted[0] = intent.getBooleanExtra(UsbManager.EXTRA_PERMISSION_GRANTED, false);
				answered.countDown();
			}
		};
		SignetActivity.registerUsbReceiver(context, receiver, new IntentFilter(ACTION_PERMISSION));
		try {
			Intent intent = new Intent(ACTION_PERMISSION);
			intent.setPackage(context.getPackageName());
			int flags = Build.VERSION.SDK_INT >= 31 ? FLAG_MUTABLE : 0;
			manager.requestPermission(device, PendingIntent.getBroadcast(context, 1, intent, flags));
			// Give the user time to read Android's question.
			answered.await(60, TimeUnit.SECONDS);
		} catch (InterruptedException e) {
			// Treated as "no"
		} finally {
			context.unregisterReceiver(receiver);
		}
		return granted[0];
	}

	// Whether a YubiKey with a keyboard ("OTP") interface is plugged in.
	// Doesn't ask for permission or open it. The unlock screen then
	// doesn't warn about NFC being off.
	public static boolean isPluggedIn() {
		Activity activity = QtNative.activity();
		if (activity == null) {
			return false;
		}
		UsbManager manager = (UsbManager) activity.getSystemService(Context.USB_SERVICE);
		if (manager == null) {
			return false;
		}
		for (UsbDevice device : manager.getDeviceList().values()) {
			if (device.getVendorId() == YUBICO_VID && otpInterface(device) != null) {
				return true;
			}
		}
		return false;
	}

	// Opens the first YubiKey found. Returns OPEN_OK, OPEN_NO_KEY, or
	// OPEN_DENIED if a key is there but the user didn't allow it.
	public static int open() {
		close();
		Activity activity = QtNative.activity();
		if (activity == null) {
			return OPEN_NO_KEY;
		}
		UsbManager manager = (UsbManager) activity.getSystemService(Context.USB_SERVICE);
		if (manager == null) {
			return OPEN_NO_KEY;
		}
		UsbDevice found = null;
		UsbInterface intf = null;
		for (UsbDevice device : manager.getDeviceList().values()) {
			if (device.getVendorId() != YUBICO_VID) {
				continue;
			}
			UsbInterface i = otpInterface(device);
			if (i != null) {
				found = device;
				intf = i;
				break;
			}
		}
		if (found == null) {
			return OPEN_NO_KEY;
		}
		if (!manager.hasPermission(found) && !askPermission(activity, manager, found)) {
			Log.d(TAG, "USB permission for the YubiKey refused");
			return OPEN_DENIED;
		}
		UsbDeviceConnection connection = manager.openDevice(found);
		if (connection == null) {
			return OPEN_DENIED;
		}
		// Takes the interface from Android's keyboard driver while we use it,
		// so the YubiKey can't type into the phone meanwhile.
		if (!connection.claimInterface(intf, true)) {
			connection.close();
			return OPEN_DENIED;
		}
		synchronized (sLock) {
			sConnection = connection;
			sInterface = intf;
		}
		Log.d(TAG, "Opened YubiKey " + found.getProductId());
		return OPEN_OK;
	}

	public static boolean getFeature(byte[] report) {
		synchronized (sLock) {
			if (sConnection == null || report.length != 8) {
				return false;
			}
			int type = UsbConstants.USB_DIR_IN | UsbConstants.USB_TYPE_CLASS | 0x01; // to interface
			int n = sConnection.controlTransfer(type, HID_GET_REPORT, FEATURE_REPORT, sInterface.getId(),
							    report, 8, TIMEOUT_MS);
			return n == 8;
		}
	}

	public static boolean setFeature(byte[] report) {
		synchronized (sLock) {
			if (sConnection == null || report.length != 8) {
				return false;
			}
			int type = UsbConstants.USB_DIR_OUT | UsbConstants.USB_TYPE_CLASS | 0x01; // to interface
			int n = sConnection.controlTransfer(type, HID_SET_REPORT, FEATURE_REPORT, sInterface.getId(),
							    report, 8, TIMEOUT_MS);
			return n == 8;
		}
	}

	public static void close() {
		synchronized (sLock) {
			if (sConnection != null) {
				sConnection.releaseInterface(sInterface);
				sConnection.close();
			}
			sConnection = null;
			sInterface = null;
		}
	}
}

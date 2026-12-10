// Copyright One store Co., Ltd.
package com.epicgames.unreal;

import android.app.Activity;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;

import com.onestore.extern.licensing.AppLicenseChecker;
import com.onestore.extern.licensing.LicenseCheckerListener;

import java.util.concurrent.atomic.AtomicInteger;

/**
 * Java half of the ONE store App License Checker (com.onestorecorp.sdk:sdk-licensing) integration.
 * Only copied into the APK when UONEstoreRuntimeSettings::bEnableAppLicenseCheck is set.
 *
 * Bound from C++ through UE::Jni::FONEstoreLicenseHelper (OnlineJniONEstoreLicenseHelper.h). Every
 * public static method below must keep its exact signature; the native must match the C++ declaration.
 *
 *   initialize(String)                                                 (Ljava/lang/String;)V
 *   queryLicense(int, boolean)                                         (IZ)V
 *   destroy()                                                          ()V
 *   native nativeLicenseResult(int, int, int, String, String, String, String)
 *                                                                      (IIILjava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)V
 *
 * The SDK reports through a listener fixed at AppLicenseChecker.get() time and carries no request id,
 * so exactly one query is in flight at a time; the C++ side coalesces callers. AppLicenseChecker must be
 * created and driven on the main looper; listener callbacks arrive on SDK threads and are forwarded to
 * the native as-is (C++ marshals them to the game thread).
 */
public final class ONEstoreLicenseHelper {
	private static final String TAG = "ONEstoreLicenseHelper";

	// Shared with EONEstoreLicenseStatus.
	public static final int STATUS_GRANTED = 1;
	public static final int STATUS_DENIED = 2;
	public static final int STATUS_ERROR = 3;

	// Plugin-defined codes, shared with EONEstoreResponseCode.
	private static final int CODE_NOT_INITIALIZED = -100;
	private static final int CODE_EXCEPTION = -103;
	private static final int CODE_ALREADY_PENDING = -114;

	private static final Handler mainHandler = new Handler(Looper.getMainLooper());
	private static final AtomicInteger inFlightRequest = new AtomicInteger(0);
	private static volatile String publicKey = "";
	private static volatile String packageName = "";
	private static volatile boolean inFlightStrict = false;
	private static AppLicenseChecker checker; // main thread only

	private ONEstoreLicenseHelper() {}

	public static native void nativeLicenseResult(int requestId, int status, int errorCode, String license, String signature, String message, String packageName);

	/** Remembers the Developer Center public key; the checker itself is created lazily on the first query. */
	public static void initialize(String base64PublicKey) {
		publicKey = base64PublicKey == null ? "" : base64PublicKey;
		Log.d(TAG, "initialize (public key " + (publicKey.isEmpty() ? "EMPTY" : "set") + ")");
	}

	/** AppLicenseChecker.queryLicense() (cached, fast) or strictQueryLicense() (server round trip). */
	public static void queryLicense(final int requestId, final boolean strict) {
		runOnUi(() -> {
			if (!inFlightRequest.compareAndSet(0, requestId)) {
				report(requestId, STATUS_ERROR, CODE_ALREADY_PENDING, null, null, "a license check is already in progress");
				return;
			}
			Activity activity = GameActivity.Get();
			if (activity == null) {
				inFlightRequest.set(0);
				report(requestId, STATUS_ERROR, CODE_NOT_INITIALIZED, null, null, "GameActivity is null");
				return;
			}
			try {
				packageName = activity.getPackageName();
				if (checker == null) {
					checker = AppLicenseChecker.get(activity, publicKey, listener);
				}
				inFlightStrict = strict;
				if (strict) {
					checker.strictQueryLicense();
				} else {
					checker.queryLicense();
				}
			} catch (Throwable t) {
				Log.e(TAG, "queryLicense failed", t);
				inFlightRequest.set(0);
				report(requestId, STATUS_ERROR, CODE_EXCEPTION, null, null, String.valueOf(t));
			}
		});
	}

	/** Releases the checker. Any in-flight query is dropped (C++ times it out). */
	public static void destroy() {
		runOnUi(() -> {
			inFlightRequest.set(0);
			if (checker != null) {
				try {
					checker.destroy();
				} catch (Throwable t) {
					Log.w(TAG, "destroy failed", t);
				}
				checker = null;
			}
		});
	}

	/** Called from GameActivity.onDestroy() through the UPL. */
	public static void onActivityDestroyed() {
		destroy();
	}

	private static final LicenseCheckerListener listener = new LicenseCheckerListener() {
		@Override
		public void granted(String license, String signature) {
			finish(STATUS_GRANTED, 0, license, signature, "granted");
		}

		@Override
		public void denied() {
			finish(STATUS_DENIED, 0, null, null, "denied");
		}

		@Override
		public void error(int code, String message) {
			finish(STATUS_ERROR, code, null, null, message);
		}
	};

	private static void finish(int status, int code, String license, String signature, String message) {
		final int requestId = inFlightRequest.getAndSet(0);
		if (requestId == 0) {
			Log.w(TAG, "license result without a pending request (status " + status + ") - ignored");
			return;
		}
		Log.d(TAG, "license result req=" + requestId + " status=" + status + " code=" + code + " strict=" + inFlightStrict);
		report(requestId, status, code, license, signature, message);
	}

	private static void report(int requestId, int status, int code, String license, String signature, String message) {
		try {
			nativeLicenseResult(requestId, status, code,
				license == null ? "" : license,
				signature == null ? "" : signature,
				message == null ? "" : message,
				packageName == null ? "" : packageName);
		} catch (Throwable t) {
			Log.e(TAG, "nativeLicenseResult failed", t);
		}
	}

	private static void runOnUi(Runnable r) {
		if (Looper.myLooper() == Looper.getMainLooper()) {
			r.run();
		} else {
			mainHandler.post(r);
		}
	}
}

// Copyright One store Co., Ltd.
package com.epicgames.unreal;

import android.app.Activity;
import android.os.Handler;
import android.os.Looper;
import android.text.TextUtils;
import android.util.Base64;
import android.util.Log;

import com.gaa.sdk.base.Logger;
import com.gaa.sdk.base.StoreEnvironment;
import com.gaa.sdk.iap.AcknowledgeParams;
import com.gaa.sdk.iap.ConsumeParams;
import com.gaa.sdk.iap.IapResult;
import com.gaa.sdk.iap.ProductDetail;
import com.gaa.sdk.iap.ProductDetailsParams;
import com.gaa.sdk.iap.PurchaseClient;
import com.gaa.sdk.iap.PurchaseClientStateListener;
import com.gaa.sdk.iap.PurchaseData;
import com.gaa.sdk.iap.PurchaseFlowParams;
import com.gaa.sdk.iap.RecurringProductParams;
import com.gaa.sdk.iap.SubscriptionParams;

import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.concurrent.ConcurrentHashMap;
import java.util.function.Consumer;
import java.util.function.IntConsumer;

/**
 * Java half of OnlineSubsystemONEstore. Wraps the ONE store IAP SDK v21 PurchaseClient.
 *
 * Bound from C++ through UE::Jni::FONEstoreStoreHelper (OnlineJniONEstoreStoreHelper.h). Every
 * public static method below must keep its exact signature; every static native must match the
 * C++ declaration. Signature table:
 *
 *   initialize(String, int, boolean)                                 (Ljava/lang/String;IZ)V
 *   startConnection() / endConnection()                              ()V
 *   isReady()                                                        ()Z
 *   queryProductDetails(int, String[])                               (I[Ljava/lang/String;)V
 *   launchPurchaseFlow(String,int,int,String,String,String,boolean,String,int)
 *                                                                    (Ljava/lang/String;IILjava/lang/String;Ljava/lang/String;Ljava/lang/String;ZLjava/lang/String;I)V
 *   queryPurchases(int) / getStoreInfo(int) / launchLoginFlow(int) / launchUpdateOrInstall(int) / setLogLevel(int)   (I)V
 *   finalizePurchase(String, int)                                    (Ljava/lang/String;I)V
 *   manageRecurringProduct(int, String, int)                         (ILjava/lang/String;I)V
 *   launchManageSubscription(String)                                 (Ljava/lang/String;)V
 *   getStoreType()                                                   ()I
 *
 * Threading: everything that touches an Activity or shows UI is posted to the main looper; nothing
 * blocks the calling (game) thread. SDK callbacks arrive on SDK threads and are forwarded to the
 * natives as-is; the C++ side marshals them to the game thread.
 */
public final class ONEstoreStoreHelper {
	private static final String TAG = "ONEstoreStoreHelper";

	// Shared with EONEstoreProductType
	public static final int TYPE_UNKNOWN = 0;
	public static final int TYPE_INAPP = 1;
	public static final int TYPE_SUBS = 2;
	public static final int TYPE_AUTO = 3;

	// Shared with EONEstoreFinalizeKind
	public static final int KIND_CONSUME = 0;
	public static final int KIND_ACK = 1;
	public static final int KIND_ALREADY_ACKED = 2;

	// Shared with EONEstoreFlowKind
	public static final int FLOW_LOGIN = 0;
	public static final int FLOW_UPDATE = 1;

	// Shared with EONEstoreResponseCode (never returned by the SDK itself)
	public static final int CUSTOM_NOT_INITIALIZED = -100;
	public static final int CUSTOM_NOT_FOUND = -101;
	public static final int CUSTOM_TYPE_UNRESOLVED = -102;
	public static final int CUSTOM_EXCEPTION = -103;

	private static volatile PurchaseClient client;
	private static volatile boolean ready;
	private static volatile boolean includeAuto;

	/** purchaseToken -> PurchaseData. Consume/Acknowledge/Recurring/Subscription params need the object. */
	private static final Map<String, PurchaseData> purchaseCache = new ConcurrentHashMap<>();
	/** productId -> TYPE_*. PurchaseData carries no type, so purchases are tagged from this cache. */
	private static final Map<String, Integer> productTypeCache = new ConcurrentHashMap<>();
	/** Tokens acknowledged in this process (the SDK's acknowledge listener returns the pre-update state). */
	private static final Set<String> ackedTokens = Collections.newSetFromMap(new ConcurrentHashMap<String, Boolean>());
	private static final Handler mainHandler = new Handler(Looper.getMainLooper());

	private ONEstoreStoreHelper() {}

	// =====================================================================================
	// Natives (implemented in ONEstoreJavaBridge.cpp)
	// =====================================================================================

	public static native void nativeSetupFinished(int code, String message);
	public static native void nativeServiceDisconnected();
	public static native void nativeProductDetailsResponse(int requestId, int code, String message,
			String[] productIds, int[] productTypes, String[] titles, String[] priceTexts,
			long[] priceMicros, String[] currencyCodes, String[] originalJsons);
	public static native void nativePurchasesUpdated(int code, String message,
			String[] productIds, int[] productTypes, int[] purchaseStates, String[] purchaseTokens,
			String[] orderIds, boolean[] acknowledged, int[] recurringStates, int[] quantities,
			long[] purchaseTimes, String[] developerPayloads, String[] originalJsonBase64, String[] signatures);
	public static native void nativeQueryPurchasesResponse(int requestId, int code, String message,
			String[] productIds, int[] productTypes, int[] purchaseStates, String[] purchaseTokens,
			String[] orderIds, boolean[] acknowledged, int[] recurringStates, int[] quantities,
			long[] purchaseTimes, String[] developerPayloads, String[] originalJsonBase64, String[] signatures);
	public static native void nativeFinalizeResponse(int kind, int code, String message, String purchaseToken);
	public static native void nativeRecurringResponse(int requestId, int code, String message, String purchaseToken, int action);
	public static native void nativeStoreInfoResponse(int requestId, int code, String message, String storeCode);
	public static native void nativeFlowResponse(int flowKind, int requestId, int code, String message);

	// =====================================================================================
	// Lifecycle
	// =====================================================================================

	/** Builds the PurchaseClient on the main thread (PurchaseClient.build() shows a Toast in dev mode). Non-blocking. */
	public static void initialize(final String licenseKey, final int logLevel, final boolean inIncludeAuto) {
		includeAuto = inIncludeAuto;
		runOnUi(() -> {
			try {
				if (client != null) {
					return;
				}
				Activity activity = GameActivity.Get();
				if (activity == null) {
					Log.e(TAG, "initialize: GameActivity is null");
					return;
				}
				if (logLevel >= 0) {
					Logger.setLogLevel(logLevel);
				}
				PurchaseClient.Builder builder = PurchaseClient.newBuilder(activity)
						.setListener((iapResult, purchases) -> onPurchasesUpdated(iapResult, purchases));
				if (!TextUtils.isEmpty(licenseKey)) {
					builder.setBase64PublicKey(licenseKey);
				}
				client = builder.build();
				Log.i(TAG, "PurchaseClient built (localSignatureCheck=" + !TextUtils.isEmpty(licenseKey) + ")");
			} catch (Throwable t) {
				Log.e(TAG, "initialize failed", t);
			}
		});
	}

	public static void startConnection() {
		runOnUi(() -> {
			PurchaseClient c = client;
			if (c == null) {
				nativeSetupFinished(CUSTOM_NOT_INITIALIZED, "PurchaseClient not initialized");
				return;
			}
			try {
				c.startConnection(new PurchaseClientStateListener() {
					@Override
					public void onSetupFinished(IapResult iapResult) {
						ready = iapResult.isSuccess();
						Log.i(TAG, "onSetupFinished " + describe(iapResult));
						nativeSetupFinished(iapResult.getResponseCode(), safe(iapResult.getMessage()));
					}

					@Override
					public void onServiceDisconnected() {
						ready = false;
						Log.w(TAG, "onServiceDisconnected");
						nativeServiceDisconnected();
					}
				});
			} catch (Throwable t) {
				ready = false;
				Log.e(TAG, "startConnection failed", t);
				nativeSetupFinished(CUSTOM_EXCEPTION, message(t));
			}
		});
	}

	public static void endConnection() {
		PurchaseClient c = client;
		ready = false;
		if (c != null) {
			try {
				c.endConnection();
			} catch (Throwable t) {
				Log.w(TAG, "endConnection failed", t);
			}
		}
	}

	public static boolean isReady() {
		PurchaseClient c = client;
		return c != null && c.isReady();
	}

	public static void setLogLevel(final int logLevel) {
		try {
			Logger.setLogLevel(logLevel);
		} catch (Throwable t) {
			Log.w(TAG, "setLogLevel failed", t);
		}
	}

	/** Called from GameActivity.onDestroy() through the UPL. */
	public static void onActivityDestroyed() {
		endConnection();
		client = null;
	}

	// =====================================================================================
	// Products
	// =====================================================================================

	public static void queryProductDetails(final int requestId, final String[] productIds) {
		PurchaseClient c = client;
		if (c == null) {
			sendProductDetails(requestId, CUSTOM_NOT_INITIALIZED, "PurchaseClient not initialized", null);
			return;
		}
		try {
			ProductDetailsParams params = ProductDetailsParams.newBuilder()
					.setProductIdList(Arrays.asList(productIds))
					.setProductType(PurchaseClient.ProductType.ALL)
					.build();
			c.queryProductDetailsAsync(params, (iapResult, details) -> {
				cacheProductTypes(details);
				sendProductDetails(requestId, iapResult.getResponseCode(), safe(iapResult.getMessage()), details);
			});
		} catch (Throwable t) {
			Log.e(TAG, "queryProductDetails failed", t);
			sendProductDetails(requestId, CUSTOM_EXCEPTION, message(t), null);
		}
	}

	// =====================================================================================
	// Purchase
	// =====================================================================================

	public static void launchPurchaseFlow(final String productId, final int typeHint, final int quantity,
			final String developerPayload, final String productName, final String gameUserId,
			final boolean promotionApplicable, final String oldPurchaseToken, final int prorationMode) {
		final PurchaseClient c = client;
		if (c == null) {
			sendPurchasesUpdated(CUSTOM_NOT_INITIALIZED, "PurchaseClient not initialized", null);
			return;
		}
		resolveProductType(c, productId, typeHint, type -> {
			if (type == TYPE_UNKNOWN) {
				sendPurchasesUpdated(CUSTOM_TYPE_UNRESOLVED, "Could not determine the product type of " + productId, null);
				return;
			}
			runOnUi(() -> {
				try {
					Activity activity = GameActivity.Get();
					PurchaseFlowParams.Builder builder = PurchaseFlowParams.newBuilder()
							.setProductId(productId)
							.setProductType(sdkProductType(type));
					if (!TextUtils.isEmpty(developerPayload)) {
						builder.setDeveloperPayload(developerPayload);
					}
					if (type == TYPE_INAPP && quantity > 1) {
						builder.setQuantity(quantity);
					}
					if (!TextUtils.isEmpty(productName)) {
						builder.setProductName(productName);
					}
					if (!TextUtils.isEmpty(gameUserId)) {
						builder.setGameUserId(gameUserId);
						builder.setPromotionApplicable(promotionApplicable);
					}
					if (!TextUtils.isEmpty(oldPurchaseToken)) {
						builder.setSubscriptionUpdateParams(PurchaseFlowParams.SubscriptionUpdateParams.newBuilder()
								.setOldPurchaseToken(oldPurchaseToken)
								.setProrationMode(sdkProrationMode(prorationMode))
								.build());
					}
					IapResult result = c.launchPurchaseFlow(activity, builder.build());
					if (!result.isSuccess()) {
						// Immediate failure (NEED_LOGIN, NEED_UPDATE, ...): no listener event will follow.
						Log.w(TAG, "launchPurchaseFlow " + describe(result));
						sendPurchasesUpdated(result.getResponseCode(), safe(result.getMessage()), null);
					}
				} catch (Throwable t) {
					Log.e(TAG, "launchPurchaseFlow failed", t);
					sendPurchasesUpdated(CUSTOM_EXCEPTION, message(t), null);
				}
			});
		});
	}

	/** PurchasesUpdatedListener: every event is forwarded; the C++ side matches it against the checkout in progress. */
	private static void onPurchasesUpdated(IapResult iapResult, List<PurchaseData> purchases) {
		if (purchases != null) {
			for (PurchaseData p : purchases) {
				cachePurchase(p, TYPE_UNKNOWN);
			}
		}
		Log.i(TAG, "onPurchasesUpdated " + describe(iapResult) + " count=" + (purchases == null ? 0 : purchases.size()));
		sendPurchasesUpdated(iapResult.getResponseCode(), safe(iapResult.getMessage()), purchases);
	}

	// =====================================================================================
	// Owned purchases
	// =====================================================================================

	/** queryPurchasesAsync(INAPP) -> (SUBS) -> (AUTO if enabled), aggregated into one response. ALL is not allowed here. */
	public static void queryPurchases(final int requestId) {
		PurchaseClient c = client;
		if (c == null) {
			sendQueryPurchases(requestId, CUSTOM_NOT_INITIALIZED, "PurchaseClient not initialized", null);
			return;
		}
		queryAllPurchases(c, new ArrayList<>(), (code, message, all) -> sendQueryPurchases(requestId, code, message, all));
	}

	private interface PurchasesCallback {
		void done(int code, String message, List<PurchaseData> purchases);
	}

	private static void queryAllPurchases(PurchaseClient c, List<PurchaseData> accumulator, PurchasesCallback callback) {
		List<String> types = new ArrayList<>();
		types.add(PurchaseClient.ProductType.INAPP);
		types.add(PurchaseClient.ProductType.SUBS);
		if (includeAuto) {
			types.add(PurchaseClient.ProductType.AUTO);
		}
		queryPurchasesStep(c, types, 0, accumulator, callback);
	}

	private static void queryPurchasesStep(PurchaseClient c, List<String> types, int index, List<PurchaseData> accumulator, PurchasesCallback callback) {
		if (index >= types.size()) {
			callback.done(0, "", accumulator);
			return;
		}
		final String type = types.get(index);
		try {
			c.queryPurchasesAsync(type, (iapResult, purchases) -> {
				if (!iapResult.isSuccess()) {
					Log.w(TAG, "queryPurchasesAsync(" + type + ") " + describe(iapResult));
					callback.done(iapResult.getResponseCode(), safe(iapResult.getMessage()), null);
					return;
				}
				if (purchases != null) {
					int typeInt = sdkProductTypeToInt(type);
					for (PurchaseData p : purchases) {
						cachePurchase(p, typeInt);
						accumulator.add(p);
					}
				}
				queryPurchasesStep(c, types, index + 1, accumulator, callback);
			});
		} catch (Throwable t) {
			Log.e(TAG, "queryPurchasesAsync failed", t);
			callback.done(CUSTOM_EXCEPTION, message(t), null);
		}
	}

	// =====================================================================================
	// Finalize (consume / acknowledge)
	// =====================================================================================

	public static void finalizePurchase(final String purchaseToken, final int typeHint) {
		final PurchaseClient c = client;
		if (c == null) {
			nativeFinalizeResponse(KIND_CONSUME, CUSTOM_NOT_INITIALIZED, "PurchaseClient not initialized", purchaseToken);
			return;
		}
		PurchaseData cached = purchaseCache.get(purchaseToken);
		if (cached != null) {
			finalizeWith(c, cached, purchaseToken, typeHint);
			return;
		}
		// Token from a previous launch: refresh the owned purchases, then retry once.
		queryAllPurchases(c, new ArrayList<>(), (code, message, all) -> {
			PurchaseData refreshed = purchaseCache.get(purchaseToken);
			if (refreshed == null) {
				nativeFinalizeResponse(KIND_CONSUME, CUSTOM_NOT_FOUND, "No owned purchase for this token (code " + code + ")", purchaseToken);
				return;
			}
			finalizeWith(c, refreshed, purchaseToken, typeHint);
		});
	}

	private static void finalizeWith(final PurchaseClient c, final PurchaseData purchase, final String purchaseToken, final int typeHint) {
		resolveProductType(c, purchase.getProductId(), typeHint, type -> {
			if (type == TYPE_UNKNOWN) {
				nativeFinalizeResponse(KIND_CONSUME, CUSTOM_TYPE_UNRESOLVED, "Could not determine the product type of " + purchase.getProductId(), purchaseToken);
				return;
			}
			try {
				if (type == TYPE_INAPP) {
					ConsumeParams params = ConsumeParams.newBuilder().setPurchaseData(purchase).build();
					c.consumeAsync(params, (iapResult, data) -> {
						if (iapResult.isSuccess()) {
							purchaseCache.remove(purchaseToken);
						}
						Log.i(TAG, "consumeAsync " + describe(iapResult));
						nativeFinalizeResponse(KIND_CONSUME, iapResult.getResponseCode(), safe(iapResult.getMessage()), purchaseToken);
					});
				} else {
					if (purchase.isAcknowledged() || ackedTokens.contains(purchaseToken)) {
						nativeFinalizeResponse(KIND_ALREADY_ACKED, 0, "", purchaseToken);
						return;
					}
					AcknowledgeParams params = AcknowledgeParams.newBuilder().setPurchaseData(purchase).build();
					c.acknowledgeAsync(params, (iapResult, data) -> {
						if (iapResult.isSuccess()) {
							ackedTokens.add(purchaseToken);
						}
						Log.i(TAG, "acknowledgeAsync " + describe(iapResult));
						nativeFinalizeResponse(KIND_ACK, iapResult.getResponseCode(), safe(iapResult.getMessage()), purchaseToken);
					});
				}
			} catch (Throwable t) {
				Log.e(TAG, "finalizePurchase failed", t);
				nativeFinalizeResponse(type == TYPE_INAPP ? KIND_CONSUME : KIND_ACK, CUSTOM_EXCEPTION, message(t), purchaseToken);
			}
		});
	}

	// =====================================================================================
	// ONE store specific flows
	// =====================================================================================

	public static void manageRecurringProduct(final int requestId, final String purchaseToken, final int action) {
		PurchaseClient c = client;
		if (c == null) {
			nativeRecurringResponse(requestId, CUSTOM_NOT_INITIALIZED, "PurchaseClient not initialized", purchaseToken, action);
			return;
		}
		PurchaseData purchase = purchaseCache.get(purchaseToken);
		if (purchase == null) {
			nativeRecurringResponse(requestId, CUSTOM_NOT_FOUND, "No owned purchase for this token", purchaseToken, action);
			return;
		}
		try {
			RecurringProductParams params = RecurringProductParams.newBuilder()
					.setPurchaseData(purchase)
					.setRecurringAction(action == 0 ? "CANCEL" : "REACTIVATE")
					.build();
			c.manageRecurringProductAsync(params, (iapResult, data, resultAction) -> {
				int actionInt = "CANCEL".equals(resultAction) ? 0 : 1;
				nativeRecurringResponse(requestId, iapResult.getResponseCode(), safe(iapResult.getMessage()), purchaseToken, actionInt);
			});
		} catch (Throwable t) {
			Log.e(TAG, "manageRecurringProduct failed", t);
			nativeRecurringResponse(requestId, CUSTOM_EXCEPTION, message(t), purchaseToken, action);
		}
	}

	/** Empty token opens the full subscription list. */
	public static void launchManageSubscription(final String purchaseToken) {
		runOnUi(() -> {
			PurchaseClient c = client;
			if (c == null) {
				Log.w(TAG, "launchManageSubscription: PurchaseClient not initialized");
				return;
			}
			try {
				SubscriptionParams params = null;
				if (!TextUtils.isEmpty(purchaseToken)) {
					PurchaseData purchase = purchaseCache.get(purchaseToken);
					if (purchase != null) {
						params = SubscriptionParams.newBuilder().setPurchaseData(purchase).build();
					}
				}
				c.launchManageSubscription(GameActivity.Get(), params);
			} catch (Throwable t) {
				Log.e(TAG, "launchManageSubscription failed", t);
			}
		});
	}

	public static void getStoreInfo(final int requestId) {
		PurchaseClient c = client;
		if (c == null) {
			nativeStoreInfoResponse(requestId, CUSTOM_NOT_INITIALIZED, "PurchaseClient not initialized", "");
			return;
		}
		try {
			c.getStoreInfoAsync((iapResult, storeCode) ->
					nativeStoreInfoResponse(requestId, iapResult.getResponseCode(), safe(iapResult.getMessage()), safe(storeCode)));
		} catch (Throwable t) {
			Log.e(TAG, "getStoreInfo failed", t);
			nativeStoreInfoResponse(requestId, CUSTOM_EXCEPTION, message(t), "");
		}
	}

	public static void launchLoginFlow(final int requestId) {
		runOnUi(() -> {
			PurchaseClient c = client;
			if (c == null) {
				nativeFlowResponse(FLOW_LOGIN, requestId, CUSTOM_NOT_INITIALIZED, "PurchaseClient not initialized");
				return;
			}
			try {
				c.launchLoginFlowAsync(GameActivity.Get(), iapResult ->
						nativeFlowResponse(FLOW_LOGIN, requestId, iapResult.getResponseCode(), safe(iapResult.getMessage())));
			} catch (Throwable t) {
				Log.e(TAG, "launchLoginFlow failed", t);
				nativeFlowResponse(FLOW_LOGIN, requestId, CUSTOM_EXCEPTION, message(t));
			}
		});
	}

	public static void launchUpdateOrInstall(final int requestId) {
		runOnUi(() -> {
			PurchaseClient c = client;
			if (c == null) {
				nativeFlowResponse(FLOW_UPDATE, requestId, CUSTOM_NOT_INITIALIZED, "PurchaseClient not initialized");
				return;
			}
			try {
				c.launchUpdateOrInstallFlow(GameActivity.Get(), iapResult ->
						nativeFlowResponse(FLOW_UPDATE, requestId, iapResult.getResponseCode(), safe(iapResult.getMessage())));
			} catch (Throwable t) {
				Log.e(TAG, "launchUpdateOrInstall failed", t);
				nativeFlowResponse(FLOW_UPDATE, requestId, CUSTOM_EXCEPTION, message(t));
			}
		});
	}

	/** 0 UNKNOWN, 1 ONESTORE, 2 VENDING (Google Play), 3 ETC. Works before the client is connected. */
	public static int getStoreType() {
		try {
			Activity activity = GameActivity.Get();
			if (activity == null) {
				return 0;
			}
			switch (StoreEnvironment.getStoreType(activity)) {
				case StoreEnvironment.StoreType.ONESTORE: return 1;
				case StoreEnvironment.StoreType.VENDING:  return 2;
				case StoreEnvironment.StoreType.ETC:      return 3;
				default:                                  return 0;
			}
		} catch (Throwable t) {
			Log.w(TAG, "getStoreType failed", t);
			return 0;
		}
	}

	// =====================================================================================
	// Product type resolution
	// =====================================================================================

	/** hint -> cache -> single queryProductDetailsAsync(ALL). Never guesses. */
	private static void resolveProductType(PurchaseClient c, String productId, int typeHint, IntConsumer callback) {
		if (typeHint != TYPE_UNKNOWN) {
			callback.accept(typeHint);
			return;
		}
		Integer cached = productTypeCache.get(productId);
		if (cached != null && cached != TYPE_UNKNOWN) {
			callback.accept(cached);
			return;
		}
		try {
			ProductDetailsParams params = ProductDetailsParams.newBuilder()
					.setProductIdList(Collections.singletonList(productId))
					.setProductType(PurchaseClient.ProductType.ALL)
					.build();
			c.queryProductDetailsAsync(params, (iapResult, details) -> {
				cacheProductTypes(details);
				Integer resolved = productTypeCache.get(productId);
				callback.accept(resolved == null ? TYPE_UNKNOWN : resolved);
			});
		} catch (Throwable t) {
			Log.e(TAG, "resolveProductType failed", t);
			callback.accept(TYPE_UNKNOWN);
		}
	}

	private static void cacheProductTypes(List<ProductDetail> details) {
		if (details == null) {
			return;
		}
		for (ProductDetail d : details) {
			if (d != null && d.getProductId() != null) {
				int type = productTypeOf(d);
				if (type != TYPE_UNKNOWN) {
					productTypeCache.put(d.getProductId(), type);
				}
			}
		}
	}

	private static void cachePurchase(PurchaseData p, int typeHint) {
		if (p == null || p.getPurchaseToken() == null) {
			return;
		}
		purchaseCache.put(p.getPurchaseToken(), p);
		if (typeHint != TYPE_UNKNOWN && p.getProductId() != null) {
			productTypeCache.put(p.getProductId(), typeHint);
		}
		if (p.isAcknowledged()) {
			ackedTokens.remove(p.getPurchaseToken());
		}
	}

	/** Compares against the SDK constants; no string literals of our own. */
	private static int productTypeOf(ProductDetail d) {
		return sdkProductTypeToInt(d.getType());
	}

	private static int sdkProductTypeToInt(String sdkType) {
		if (sdkType == null) {
			return TYPE_UNKNOWN;
		}
		if (PurchaseClient.ProductType.INAPP.equals(sdkType)) return TYPE_INAPP;
		if (PurchaseClient.ProductType.SUBS.equals(sdkType))  return TYPE_SUBS;
		if (PurchaseClient.ProductType.AUTO.equals(sdkType))  return TYPE_AUTO;
		// Defensive fallback for unexpected spellings.
		String lower = sdkType.toLowerCase();
		if (lower.contains("sub"))   return TYPE_SUBS;
		if (lower.contains("auto"))  return TYPE_AUTO;
		if (lower.contains("inapp")) return TYPE_INAPP;
		return TYPE_UNKNOWN;
	}

	private static String sdkProductType(int type) {
		switch (type) {
			case TYPE_SUBS: return PurchaseClient.ProductType.SUBS;
			case TYPE_AUTO: return PurchaseClient.ProductType.AUTO;
			default:        return PurchaseClient.ProductType.INAPP;
		}
	}

	private static int sdkProrationMode(int mode) {
		switch (mode) {
			case 1:  return PurchaseFlowParams.ProrationMode.IMMEDIATE_AND_CHARGE_PRORATED_PRICE;
			case 2:  return PurchaseFlowParams.ProrationMode.IMMEDIATE_WITHOUT_PRORATION;
			case 3:  return PurchaseFlowParams.ProrationMode.DEFERRED;
			default: return PurchaseFlowParams.ProrationMode.IMMEDIATE_WITH_TIME_PRORATION;
		}
	}

	// =====================================================================================
	// Marshalling
	// =====================================================================================

	private static void sendProductDetails(int requestId, int code, String message, List<ProductDetail> details) {
		int n = details == null ? 0 : details.size();
		String[] ids = new String[n];
		int[] types = new int[n];
		String[] titles = new String[n];
		String[] prices = new String[n];
		long[] micros = new long[n];
		String[] currencies = new String[n];
		String[] jsons = new String[n];
		for (int i = 0; i < n; i++) {
			ProductDetail d = details.get(i);
			ids[i] = safe(d.getProductId());
			types[i] = productTypeOf(d);
			titles[i] = safe(d.getTitle());
			prices[i] = safe(d.getPrice());
			micros[i] = parseLong(d.getPriceAmountMicros());
			currencies[i] = safe(d.getPriceCurrencyCode());
			jsons[i] = safe(d.getOriginalJson());
		}
		nativeProductDetailsResponse(requestId, code, safe(message), ids, types, titles, prices, micros, currencies, jsons);
	}

	private static final class PurchaseArrays {
		final String[] productIds;
		final int[] productTypes;
		final int[] purchaseStates;
		final String[] purchaseTokens;
		final String[] orderIds;
		final boolean[] acknowledged;
		final int[] recurringStates;
		final int[] quantities;
		final long[] purchaseTimes;
		final String[] developerPayloads;
		final String[] originalJsonBase64;
		final String[] signatures;

		PurchaseArrays(List<PurchaseData> list) {
			int n = list == null ? 0 : list.size();
			productIds = new String[n];
			productTypes = new int[n];
			purchaseStates = new int[n];
			purchaseTokens = new String[n];
			orderIds = new String[n];
			acknowledged = new boolean[n];
			recurringStates = new int[n];
			quantities = new int[n];
			purchaseTimes = new long[n];
			developerPayloads = new String[n];
			originalJsonBase64 = new String[n];
			signatures = new String[n];
			for (int i = 0; i < n; i++) {
				PurchaseData p = list.get(i);
				productIds[i] = safe(p.getProductId());
				Integer type = p.getProductId() == null ? null : productTypeCache.get(p.getProductId());
				productTypes[i] = type == null ? TYPE_UNKNOWN : type;
				purchaseStates[i] = p.getPurchaseState();
				purchaseTokens[i] = safe(p.getPurchaseToken());
				orderIds[i] = safe(p.getOrderId());
				acknowledged[i] = p.isAcknowledged();
				recurringStates[i] = p.getRecurringState();
				quantities[i] = p.getQuantity();
				purchaseTimes[i] = p.getPurchaseTime();
				developerPayloads[i] = safe(p.getDeveloperPayload());
				originalJsonBase64[i] = base64(p.getOriginalJson());
				signatures[i] = safe(p.getSignature());
			}
		}
	}

	private static void sendPurchasesUpdated(int code, String message, List<PurchaseData> purchases) {
		PurchaseArrays a = new PurchaseArrays(purchases);
		nativePurchasesUpdated(code, safe(message), a.productIds, a.productTypes, a.purchaseStates, a.purchaseTokens, a.orderIds,
				a.acknowledged, a.recurringStates, a.quantities, a.purchaseTimes, a.developerPayloads, a.originalJsonBase64, a.signatures);
	}

	private static void sendQueryPurchases(int requestId, int code, String message, List<PurchaseData> purchases) {
		PurchaseArrays a = new PurchaseArrays(purchases);
		nativeQueryPurchasesResponse(requestId, code, safe(message), a.productIds, a.productTypes, a.purchaseStates, a.purchaseTokens, a.orderIds,
				a.acknowledged, a.recurringStates, a.quantities, a.purchaseTimes, a.developerPayloads, a.originalJsonBase64, a.signatures);
	}

	// =====================================================================================
	// Utilities
	// =====================================================================================

	private static void runOnUi(Runnable r) {
		if (Looper.myLooper() == Looper.getMainLooper()) {
			r.run();
		} else {
			mainHandler.post(r);
		}
	}

	private static String safe(String s) {
		return s == null ? "" : s;
	}

	private static String message(Throwable t) {
		return t.getClass().getSimpleName() + ": " + safe(t.getMessage());
	}

	private static String describe(IapResult r) {
		return r == null ? "null" : ("code=" + r.getResponseCode() + " msg=" + safe(r.getMessage()));
	}

	private static long parseLong(String s) {
		if (s == null) {
			return 0L;
		}
		try {
			return Long.parseLong(s.trim());
		} catch (NumberFormatException e) {
			return 0L;
		}
	}

	private static String base64(String s) {
		if (s == null) {
			return "";
		}
		return Base64.encodeToString(s.getBytes(StandardCharsets.UTF_8), Base64.NO_WRAP);
	}
}

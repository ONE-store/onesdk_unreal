// Copyright One store Co., Ltd.
package com.onestorecorp.sdk.unreal;

import android.app.Activity;
import android.content.Context;
import android.os.Handler;
import android.os.Looper;
import android.text.TextUtils;
import android.util.Log;

import com.onestorecorp.onesdk.OneSdk;
import com.onestorecorp.onesdk.purchase.api.*;
import com.onestorecorp.onesdk.purchase.api.onestore.*;
import com.onestorecorp.onesdk.purchase.api.googleplay.GooglePlayExtensions;

import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.util.ArrayList;
import java.util.Collections;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

/**
 * Bridge between C++ (JNI) and ONEsdk (OneSdk.purchase).
 *
 * Purchase policies (lazy connect, queue, reconnect, 15-second limit, one callback, main thread, one purchase at a time, input validation, failure logs)
 * are all handled by the ONEsdk neutral implementation. This class converts between Unreal values (JSON) and ONEsdk types, and keeps
 * ProductDetails and PurchaseData so JNI does not carry objects (they are passed back for purchase and confirmation).
 *
 * Flavor decides which store adapters (onesdk-purchase-onestore, onesdk-purchase-googleplay) are included.
 * The ONE store contract (purchase.api.onestore) is always in onesdk, so this file compiles the same for every Flavor.
 *
 * Two entry points: async invoke (result once via nativeOnResult with requestId) and sync invokeSync.
 */
public final class OneSdkBridge {
    private static final String TAG = "OneSDK";
    private static final int FACADE_CODE = -1;

    private static final Handler main = new Handler(Looper.getMainLooper());

    private static boolean initialized;
    private static String includedStores = "";
    private static volatile String lastStore = "";

    /** Product ID -> ProductDetails (needed to purchase), purchase token -> PurchaseData (needed to confirm and for extensions). Main thread only */
    private static final Map<String, ProductDetails> products = new HashMap<>();
    private static final Map<String, PurchaseData> purchases = new HashMap<>();

    private OneSdkBridge() { }

    /** Result of one call - exactly once */
    public static native void nativeOnResult(long requestId, String resultJson);

    /** Purchases completed outside the app, or pending purchases that completed */
    public static native void nativeOnPurchasesUpdated(String resultJson);

    private interface Done {
        void send(JSONObject result);
    }

    // =====================================================================
    // Entry points
    // =====================================================================

    /** @param requestId 0 means no result is returned (disconnect, etc.) */
    public static void invoke(final Activity activity, final String operation, final String argsJson, final long requestId) {
        final JSONObject args = parse(argsJson);
        main.post(() -> {
            final boolean[] sent = { false };
            Done done = result -> {
                if (sent[0] || requestId == 0) return;
                sent[0] = true;
                nativeOnResult(requestId, result.toString());
            };
            try {
                ensureInit(activity);
                dispatch(activity, operation, args, done);
            } catch (Throwable t) {
                Log.e(TAG, "[unreal] " + operation + " threw", t);
                done.send(local(operation, "ERROR", String.valueOf(t)));
            }
        });
    }

    public static String invokeSync(final Activity activity, final String operation, final String argsJson) {
        try {
            JSONObject args = parse(argsJson);
            switch (operation) {
                case "configure":
                    ensureInit(activity);
                    configure(args);
                    return "";
                case "setDebugLog":
                    OneSdk.setDebugLog(args.optBoolean("enabled"));
                    return "";
                case "activeStore":
                    ensureInit(activity);
                    return activeStore();
                case "storeType":
                    ensureInit(activity);
                    return storeType(activity);
                default:
                    if (operation.startsWith("playstore:")) {
                        ensureInit(activity);
                        return playStoreSync(operation.substring("playstore:".length()), args);
                    }
                    Log.e(TAG, "[unreal] unknown sync operation: " + operation);
                    return "";
            }
        } catch (Throwable t) {
            Log.e(TAG, "[unreal] " + operation + " threw", t);
            return "";
        }
    }

    private static synchronized void ensureInit(Activity activity) {
        if (initialized) return;
        initialized = true;
        OneSdk.initialize(activity.getApplication());
    }

    private static void dispatch(Activity activity, String operation, JSONObject args, Done done) {
        switch (operation) {
            case "connect":
                OneSdk.purchase.connect(r -> done.send(json(r)));
                break;
            case "disconnect":
                OneSdk.purchase.disconnect();
                break;
            case "queryProductDetails":
                queryProductDetails(args, done);
                break;
            case "purchase":
                purchase(activity, args, done);
                break;
            case "consume":
            case "acknowledge":
                confirm(operation, args, done);
                break;
            case "queryPurchases":
                OneSdk.purchase.queryPurchases(ProductType.valueOf(args.optString("productType", "INAPP")), r -> done.send(json(r)));
                break;
            case "launchManageSubscription":
                launchManageSubscription(activity, operation, args, done);
                break;
            default:
                if (operation.startsWith("onestore:")) {
                    oneStore(activity, operation, args, done);
                } else if (operation.startsWith("playstore:")) {
                    playStore(activity, operation, args, done);
                } else {
                    done.send(local(operation, "DEVELOPER_ERROR", "unknown operation: " + operation));
                }
                break;
        }
    }

    // =====================================================================
    // Configuration
    // =====================================================================

    /** Once before the first request - public key and purchase update listener. After the first request, ONEsdk logs a warning and ignores it */
    private static void configure(JSONObject args) {
        includedStores = args.optString("includedStores", "");
        OneSdk.setDebugLog(args.optBoolean("debugLog", false));

        PurchaseConfig.Builder builder = PurchaseConfig.builder()
                .purchasesUpdatedListener(result -> main.post(() -> nativeOnPurchasesUpdated(json(result).toString())));
        String publicKey = args.optString("publicKey", "");
        if (!TextUtils.isEmpty(publicKey)) builder.publicKey(publicKey);
        OneSdk.purchase.configure(builder.build());
    }

    private static OneStoreExtensions oneStoreExtensions() {
        return OneSdk.purchase.storeExtensions(OneStoreExtensions.class);
    }

    private static GooglePlayExtensions playStoreExtensions() {
        return OneSdk.purchase.storeExtensions(GooglePlayExtensions.class);
    }

    /** The store with extensions (the adapter ONEsdk core picked), otherwise the store of the last result or the store in the build */
    private static String activeStore() {
        if (oneStoreExtensions() != null) return "onestore";
        if (playStoreExtensions() != null) return "googleplay";
        if (!TextUtils.isEmpty(lastStore)) return lastStore;
        return includedStores.contains("googleplay") ? "googleplay" : "";
    }

    // =====================================================================
    // Purchase
    // =====================================================================

    private static void queryProductDetails(JSONObject args, Done done) {
        List<String> ids = new ArrayList<>();
        JSONArray idsJson = args.optJSONArray("productIds");
        if (idsJson != null) {
            for (int i = 0; i < idsJson.length(); i++) ids.add(idsJson.optString(i));
        }
        OneSdk.purchase.queryProductDetails(ids, ProductType.valueOf(args.optString("productType", "INAPP")), r -> done.send(json(r)));
    }

    /** PurchaseParams is built from ProductDetails. For a product not queried yet, query it once, then purchase */
    private static void purchase(final Activity activity, final JSONObject args, final Done done) {
        final String productId = args.optString("productId");
        ProductDetails product = products.get(productId);
        if (product != null) {
            launchPurchase(activity, product, args, done);
            return;
        }
        OneSdk.purchase.queryProductDetails(Collections.singletonList(productId),
                ProductType.valueOf(args.optString("productType", "INAPP")), r -> {
                    json(r); // keeps them
                    ProductDetails found = products.get(productId);
                    if (found != null) {
                        launchPurchase(activity, found, args, done);
                    } else if (r.status() != PurchaseStatus.OK) {
                        done.send(withOperation(json(r), "purchase"));
                    } else {
                        done.send(local("purchase", "ITEM_UNAVAILABLE", "product not found: " + productId));
                    }
                });
    }

    private static void launchPurchase(Activity activity, ProductDetails product, JSONObject args, Done done) {
        PurchaseParams.Builder builder = PurchaseParams.builder(product);
        int quantity = args.optInt("quantity", 1);
        if (quantity > 1) builder.quantity(quantity);

        JSONObject update = args.optJSONObject("subscriptionUpdate");
        if (update != null) {
            JSONObject old = update.optJSONObject("oldPurchase");
            PurchaseData oldPurchase = old != null ? purchases.get(old.optString("purchaseToken")) : null;
            if (oldPurchase == null) {
                done.send(local("purchase", "DEVELOPER_ERROR", "subscriptionUpdate: old purchase not found — query purchases first"));
                return;
            }
            builder.subscriptionUpdate(oldPurchase, ReplacementMode.valueOf(update.optString("replacementMode", "WITH_TIME_PRORATION")));
        }

        // Send only the active store's options (ONEsdk ignores other stores' options and logs a warning)
        if (oneStoreExtensions() != null) {
            JSONObject o = args.optJSONObject("oneStore");
            if (Json.hasValues(o)) {
                OneStorePurchaseOptions.Builder options = OneStorePurchaseOptions.builder();
                if (!TextUtils.isEmpty(o.optString("developerPayload"))) options.developerPayload(o.optString("developerPayload"));
                if (!TextUtils.isEmpty(o.optString("productName"))) options.productName(o.optString("productName"));
                if (o.optBoolean("applyPromotion")) options.applyPromotion(o.optString("gameUserId"));
                builder.storeOptions(options.build());
            }
        } else if (Json.hasValues(args.optJSONObject("googlePlay"))) {
            builder.storeOptions(PlayOptions.build(args.optJSONObject("googlePlay")));
        }

        OneSdk.purchase.purchase(activity, builder.build(), r -> done.send(json(r)));
    }

    /** consume and acknowledge - use the kept PurchaseData; if missing, query that product type once to find it */
    private static void confirm(final String operation, JSONObject args, final Done done) {
        JSONObject purchase = args.optJSONObject("purchase");
        final String token = purchase != null ? purchase.optString("purchaseToken") : "";
        withPurchaseData(operation, token, purchase != null ? purchase.optString("productType", "INAPP") : "INAPP", done, data -> {
            if ("consume".equals(operation)) OneSdk.purchase.consume(data, r -> done.send(json(r)));
            else OneSdk.purchase.acknowledge(data, r -> done.send(json(r)));
        });
    }

    private interface DataAction {
        void run(PurchaseData data);
    }

    private static void withPurchaseData(final String operation, final String token, String type, final Done done, final DataAction action) {
        PurchaseData cached = purchases.get(token);
        if (cached != null) {
            action.run(cached);
            return;
        }
        if (TextUtils.isEmpty(token)) {
            done.send(local(operation, "DEVELOPER_ERROR", "purchase has no purchaseToken"));
            return;
        }
        OneSdk.purchase.queryPurchases(ProductType.valueOf(type), r -> {
            json(r); // keeps them
            PurchaseData found = purchases.get(token);
            if (found != null) action.run(found);
            else if (r.status() != PurchaseStatus.OK) done.send(withOperation(json(r), operation));
            else done.send(local(operation, "ITEM_NOT_OWNED", "purchase not found — already consumed, acknowledged or refunded"));
        });
    }

    // =====================================================================
    // ONE store extensions - storeExtensions is null when the ONE store adapter is not active
    // =====================================================================

    private static void oneStore(Activity activity, String operation, JSONObject args, final Done done) {
        final String op = operation.substring("onestore:".length());
        OneStoreExtensions ext = oneStoreExtensions();
        if (ext == null) {
            done.send(local(op, "DEVELOPER_ERROR", "ONE store extensions are not available — the active store is not ONE store"));
            return;
        }
        switch (op) {
            case "manageRecurringProduct": {
                JSONObject p = args.optJSONObject("purchase");
                final RecurringAction action = RecurringAction.valueOf(args.optString("action", "CANCEL"));
                withPurchaseData(op, p != null ? p.optString("purchaseToken") : "", "AUTO", done,
                        data -> ext.manageRecurringProduct(data, action, r -> done.send(json(r))));
                break;
            }
            case "fetchStoreCode":
                ext.fetchStoreCode((r, storeCode) -> {
                    JSONObject o = json(r);
                    JSONObject extra = new JSONObject();
                    Json.put(extra, "storeCode", Json.nz(storeCode));
                    Json.put(o, "extra", extra);
                    done.send(o);
                });
                break;
            case "launchSignInFlow":
                ext.launchSignInFlow(activity, r -> done.send(json(r)));
                break;
            case "launchUpdateOrInstallFlow":
                ext.launchUpdateOrInstallFlow(activity, r -> done.send(json(r)));
                break;
            case "queryLicense":
                ext.queryLicense(activity, args.optString("publicKey"), r -> done.send(json(r)));
                break;
            case "strictQueryLicense":
                ext.strictQueryLicense(activity, args.optString("publicKey"), r -> done.send(json(r)));
                break;
            default:
                done.send(local(op, "FEATURE_NOT_SUPPORTED", "unknown ONE store extension: " + op));
                break;
        }
    }

    // =====================================================================
    // Google Play extensions - storeExtensions is null when the Google Play adapter is not active
    // =====================================================================

    private static void playStore(Activity activity, String operation, JSONObject args, final Done done) {
        final String op = operation.substring("playstore:".length());
        GooglePlayExtensions ext = playStoreExtensions();
        if (ext == null) {
            done.send(local(op, "DEVELOPER_ERROR", "Google Play extensions are not available — the active store is not Google Play"));
            return;
        }
        done.send(local(op, "FEATURE_NOT_SUPPORTED", "unknown Google Play extension: " + op));
    }

    /** Subscription management screen of the active store (store-neutral OneSdk.purchase). A null purchase opens the subscription list */
    private static void launchManageSubscription(Activity activity, String op, JSONObject args, Done done) {
        JSONObject p = args.optJSONObject("purchase");
        OneSdk.purchase.launchManageSubscription(activity, p != null ? purchases.get(p.optString("purchaseToken")) : null);
        done.send(local(op, "OK", ""));
    }

    /** accountId and profileId - read from the kept PurchaseData. Empty if none */
    private static String playStoreSync(String op, JSONObject args) {
        GooglePlayExtensions ext = playStoreExtensions();
        JSONObject p = args.optJSONObject("purchase");
        PurchaseData data = p != null ? purchases.get(p.optString("purchaseToken")) : null;
        if (ext == null || data == null) return "";
        switch (op) {
            case "accountId":
                return Json.nz(ext.obfuscatedAccountId(data));
            case "profileId":
                return Json.nz(ext.obfuscatedProfileId(data));
            default:
                Log.e(TAG, "[unreal] unknown Google Play extension: " + op);
                return "";
        }
    }

    /** Installer store - from the ONE store extension when available (includes developer mode), otherwise from the installer name */
    private static String storeType(Context context) {
        OneStoreExtensions ext = oneStoreExtensions();
        if (ext != null) return ext.storeType(context).name();
        try {
            String installer = context.getPackageManager().getInstallerPackageName(context.getPackageName());
            if (installer == null) return "UNKNOWN";
            if ("com.android.vending".equals(installer)) return "VENDING";
            if (installer.startsWith("com.skt.skaf") || installer.startsWith("com.onestore")) return "ONESTORE";
            return "ETC";
        } catch (Throwable t) {
            return "UNKNOWN";
        }
    }

    // =====================================================================
    // ONEsdk results -> JSON (the shape C++ reads). Received objects are kept for later calls
    // =====================================================================

    private static JSONObject diagnostics(Enum<?> status, String store, String operation, int storeCode,
                                          String storeCodeName, String message, String errorCode) {
        if (!TextUtils.isEmpty(store)) lastStore = store;
        JSONObject o = new JSONObject();
        Json.put(o, "status", status != null ? status.name() : "ERROR");
        Json.put(o, "store", Json.nz(store));
        Json.put(o, "operation", Json.nz(operation));
        Json.put(o, "storeCode", storeCode);
        Json.put(o, "storeCodeName", Json.nz(storeCodeName));
        Json.put(o, "message", Json.nz(message));
        Json.put(o, "errorCode", Json.nz(errorCode));
        return o;
    }

    static JSONObject json(PurchaseResult r) {
        JSONObject o = diagnostics(r.status(), r.store(), r.operation(), r.storeCode(), r.storeCodeName(), r.message(), r.errorCode());
        Json.put(o, "hint", Json.nz(r.hint()));
        if (r.purchase() != null) Json.put(o, "purchase", purchase(r.purchase()));
        return o;
    }

    static JSONObject json(ProductDetailsResult r) {
        JSONObject o = diagnostics(r.status(), r.store(), r.operation(), r.storeCode(), r.storeCodeName(), r.message(), r.errorCode());
        Json.put(o, "hint", Json.nz(r.hint()));
        JSONArray arr = new JSONArray();
        if (r.productDetails() != null) {
            for (ProductDetails d : r.productDetails()) arr.put(product(d));
        }
        Json.put(o, "productDetails", arr);
        return o;
    }

    static JSONObject json(PurchasesResult r) {
        JSONObject o = diagnostics(r.status(), r.store(), r.operation(), r.storeCode(), r.storeCodeName(), r.message(), r.errorCode());
        Json.put(o, "hint", Json.nz(r.hint()));
        JSONArray arr = new JSONArray();
        if (r.purchases() != null) {
            for (PurchaseData p : r.purchases()) arr.put(purchase(p));
        }
        Json.put(o, "purchases", arr);
        return o;
    }

    static JSONObject json(OneStoreResult r) {
        return diagnostics(r.status(), "onestore", r.operation(), r.storeCode(), r.storeCodeName(), r.message(), r.errorCode());
    }

    static JSONObject json(LicenseResult r) {
        JSONObject o = diagnostics(r.status(), r.store(), r.operation(), r.storeCode(), r.storeCodeName(), r.message(), r.errorCode());
        JSONObject extra = new JSONObject();
        Json.put(extra, "license", Json.nz(r.license()));
        Json.put(extra, "signature", Json.nz(r.signature()));
        Json.put(o, "extra", extra);
        return o;
    }

    private static JSONObject product(ProductDetails d) {
        products.put(d.productId(), d);
        JSONObject o = new JSONObject();
        Json.put(o, "productId", d.productId());
        Json.put(o, "type", d.type().name());
        Json.put(o, "title", Json.nz(d.title()));
        // Google Play returns its localized text; ONE store is always ""
        Json.put(o, "description", Json.nz(d.description()));
        Json.put(o, "formattedPrice", Json.nz(d.formattedPrice()));
        Json.put(o, "priceMicros", d.priceMicros());
        Json.put(o, "currencyCode", Json.nz(d.currencyCode()));
        Json.put(o, "originalJson", Json.nz(d.originalJson()));
        SubscriptionDetails s = d.subscription();
        if (s != null) {
            JSONObject sub = new JSONObject();
            Json.put(sub, "billingPeriod", s.billingPeriod());
            Json.put(sub, "freeTrialPeriod", s.freeTrialPeriod());
            Json.put(sub, "introductoryPrice", s.introductoryPrice());
            Json.put(sub, "introductoryPriceMicros", s.introductoryPriceMicros());
            Json.put(sub, "introductoryPricePeriod", s.introductoryPricePeriod());
            Json.put(sub, "gracePeriod", s.gracePeriod());
            Json.put(o, "subscription", sub);
        }
        return o;
    }

    private static JSONObject purchase(PurchaseData p) {
        purchases.put(p.purchaseToken(), p);
        JSONObject o = new JSONObject();
        Json.put(o, "productId", p.productId());
        Json.put(o, "productType", p.productType().name());
        Json.put(o, "purchaseToken", p.purchaseToken());
        Json.put(o, "orderId", Json.nz(p.orderId()));
        Json.put(o, "state", p.state().name());
        Json.put(o, "isConfirmed", p.isConfirmed());
        Json.put(o, "isAutoRenewing", p.isAutoRenewing());
        Json.put(o, "purchaseTime", p.purchaseTime());
        Json.put(o, "quantity", p.quantity());
        Json.put(o, "originalJson", Json.nz(p.originalJson()));
        Json.put(o, "signature", Json.nz(p.signature()));
        return o;
    }

    /** Result made by this bridge before calling ONEsdk - errorCode is "ONESDK-<status>", as in ONEsdk */
    private static JSONObject local(String operation, String status, String message) {
        if (!"OK".equals(status)) Log.w(TAG, "[unreal] " + operation + " failed: error=ONESDK-" + status + " msg=\"" + message + "\"");
        JSONObject o = new JSONObject();
        Json.put(o, "status", status);
        Json.put(o, "store", lastStore);
        Json.put(o, "operation", operation);
        Json.put(o, "storeCode", "OK".equals(status) ? 0 : FACADE_CODE);
        Json.put(o, "storeCodeName", status);
        Json.put(o, "message", message);
        Json.put(o, "errorCode", "OK".equals(status) ? "" : "ONESDK-" + status);
        return o;
    }

    private static JSONObject withOperation(JSONObject o, String operation) {
        Json.put(o, "operation", operation);
        return o;
    }

    private static JSONObject parse(String json) {
        if (json == null || json.isEmpty()) return new JSONObject();
        try {
            return new JSONObject(json);
        } catch (JSONException e) {
            Log.e(TAG, "[unreal] bad arguments json", e);
            return new JSONObject();
        }
    }
}

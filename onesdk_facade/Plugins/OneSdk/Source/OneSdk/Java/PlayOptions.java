// Copyright One store Co., Ltd.
package com.onestorecorp.sdk.unreal;

import android.text.TextUtils;

import com.onestorecorp.onesdk.purchase.api.StorePurchaseOptions;
import com.onestorecorp.onesdk.purchase.api.googleplay.GooglePlayPurchaseOptions;

import org.json.JSONObject;

/**
 * Google Play purchase options (GooglePlayPurchaseOptions). Empty values are not passed - the builder takes @NonNull.
 */
final class PlayOptions {
    private PlayOptions() { }

    static StorePurchaseOptions build(JSONObject o) {
        GooglePlayPurchaseOptions.Builder b = GooglePlayPurchaseOptions.builder();
        if (!TextUtils.isEmpty(o.optString("basePlanId"))) b.basePlanId(o.optString("basePlanId"));
        if (!TextUtils.isEmpty(o.optString("purchaseOptionId"))) b.purchaseOptionId(o.optString("purchaseOptionId"));
        if (!TextUtils.isEmpty(o.optString("offerId"))) b.offerId(o.optString("offerId"));
        if (!TextUtils.isEmpty(o.optString("obfuscatedAccountId"))) b.obfuscatedAccountId(o.optString("obfuscatedAccountId"));
        if (!TextUtils.isEmpty(o.optString("obfuscatedProfileId"))) b.obfuscatedProfileId(o.optString("obfuscatedProfileId"));
        if (o.optBoolean("offerPersonalized")) b.offerPersonalized(true);
        return b.build();
    }
}

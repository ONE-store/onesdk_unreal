// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "OneSdkPurchaseTypes.h"
#include "AppStoreExtensions.generated.h"

/** App Store storefront - the country or region of the user's App Store account */
USTRUCT(BlueprintType)
struct ONESDK_API FAppStoreStorefront
{
	GENERATED_BODY()

	/** Country code, ISO 3166-1 alpha-3 ("KOR", "USA") - three letters, not the two-letter code ("KR") */
	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|App Store")
	FString CountryCode;

	/** Storefront ID set by Apple ("143466") */
	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|App Store")
	FString StorefrontId;

	/** False when the storefront is not known */
	bool IsValid() const { return !CountryCode.IsEmpty(); }
};

/** Storefront - not valid when it is not known */
DECLARE_DELEGATE_OneParam(FAppStoreStorefrontCallback, const FAppStoreStorefront& /*Storefront*/);

/** A promoted purchase - the product the user picked on the App Store page of the app */
DECLARE_DELEGATE_OneParam(FAppStorePromotedPurchaseHandler, const FOneSdkProductDetails& /*Product*/);

/**
 * Features only the App Store has - ONEsdk iOS storeExtensions(AppStoreExtensions.self).
 * In builds other than iOS, IsAvailable() is false, the calls end with DeveloperError and the value reads return nothing.
 */
UCLASS()
class ONESDK_API UAppStoreExtensions : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Whether App Store extensions are available - an iOS build */
	UFUNCTION(BlueprintPure, Category = "ONEsdk|App Store")
	static bool IsAvailable();

	/**
	 * Whether this device can make payments (AppStore.canMakePayments) - false when Screen Time or device management blocks purchases.
	 * For hiding the shop button or showing a notice. The setting can change while the app runs, so read it each time the shop opens.
	 * Owned purchases can still be queried and restored when it is false; a purchase attempt ends with PurchaseNotAllowed
	 */
	UFUNCTION(BlueprintPure, Category = "ONEsdk|App Store")
	static bool CanMakePayments();

	/** appAccountToken sent with the purchase (FAppStorePurchaseOptions), as a UUID string. Empty if none */
	UFUNCTION(BlueprintPure, Category = "ONEsdk|App Store")
	static FString AppAccountToken(const FOneSdkPurchaseData& Purchase);

	/**
	 * When the subscription expires or renews next (ms, Unix epoch - same unit as FOneSdkPurchaseData::PurchaseTime).
	 * 0 for INAPP, non-renewing subscriptions and purchases not received in this run
	 */
	UFUNCTION(BlueprintPure, Category = "ONEsdk|App Store")
	static int64 ExpirationTime(const FOneSdkPurchaseData& Purchase);

	/**
	 * Whether the product can be shared with the family (Product.isFamilyShareable). Answers for products received from
	 * QueryProductDetails or the promoted purchase handler in this run; false for any other product
	 */
	UFUNCTION(BlueprintPure, Category = "ONEsdk|App Store")
	static bool IsFamilyShareable(const FOneSdkProductDetails& Product);

	/** Whether this OS can deliver promoted purchases (iOS 16.4 or later). When false the handler is never called */
	UFUNCTION(BlueprintPure, Category = "ONEsdk|App Store")
	static bool IsPromotedPurchaseSupported();

	// =====================================================================
	// C++ API
	// =====================================================================

	/**
	 * Restores purchases (AppStore.sync). The App Store sign-in sheet can appear, so call it only from a user action such as a
	 * "Restore purchases" button. When it ends with Ok, call UOneSdkPurchase::QueryPurchases for each product type
	 */
	static void RestorePurchases(FOneSdkPurchaseCallback Callback);

	/**
	 * Shows the refund request sheet for a purchase. UserCanceled when the user closes the sheet.
	 * The refund itself arrives later through OnPurchasesUpdated as a Refunded purchase
	 */
	static void BeginRefundRequest(const FOneSdkPurchaseData& Purchase, FOneSdkPurchaseCallback Callback);

	/**
	 * The current storefront (Storefront.current) - for the product lineup, price notation or rules per country, or the country
	 * value sent to the server. The callback gets a storefront that is not valid when it is not known
	 */
	static void QueryStorefront(FAppStoreStorefrontCallback Callback);

	/**
	 * Shows the sheet for entering a subscription offer code. iOS 16 or later - FeatureNotSupported on iOS 15.
	 * Ok means the sheet was shown, not that a code was redeemed; a purchase made with a code arrives through OnPurchasesUpdated
	 */
	static void PresentOfferCodeRedeemSheet(FOneSdkPurchaseCallback Callback);

	/**
	 * Sets (or clears, with an unbound delegate) the handler for promoted purchases - purchases the user starts from an in-app
	 * product shown on the App Store page of the app. StoreKit only opens the app and hands over the product: the app has to call
	 * UOneSdkPurchase::Purchase with it, right away or later (after loading or a tutorial). Without that call nothing is bought.
	 *
	 * Called on the game thread, once per product. Products that arrived before the handler was set are delivered as soon as it
	 * is set, so set it once at app start, on an object that lives as long as the app
	 */
	static void SetPromotedPurchaseHandler(FAppStorePromotedPurchaseHandler Handler);
};

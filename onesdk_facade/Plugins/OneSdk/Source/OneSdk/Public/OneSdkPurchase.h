// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "OneSdkPurchaseTypes.h"
#include "OneSdkPurchase.generated.h"

/**
 * ONEsdk - store-neutral purchase API (Unreal version of OneSdk.purchase)
 *
 * The app uses only this. Store differences live in the native ONEsdk (Java adapters on Android, the App Store module on iOS).
 * On Android, Flavor in the project settings decides which adapters go into the build (ONE store only, Google Play only, both).
 * An iOS build always uses the App Store.
 *
 *   // At app start
 *   UOneSdkPurchase::Configure(Config);                 // Optional - once before the first request. Project settings are used otherwise
 *   UOneSdkPurchase::OnPurchasesUpdated().AddUObject(…); // Purchases completed outside the app
 *   UOneSdkPurchase::Connect(…)                          // Optional - signals that purchases are ready
 *       → Ok: QueryProductDetails, QueryPurchases (receives unconfirmed purchases again)
 *       → StoreActionRequired: resolve it with UOneStoreExtensions, then Connect again
 *   // Purchase button
 *   UOneSdkPurchase::Purchase(Params, …)
 *       → If Purchased and not yet confirmed, grant it (server verification recommended), then Consume a consumable or Acknowledge anything else
 *
 * Rules
 *  - Connection is automatic. The first request connects even without Connect, and the next request reconnects after a disconnect.
 *  - Callbacks run exactly once on the game thread. Calls can be made from any thread.
 *  - One purchase at a time - calling again while one is in progress returns PurchaseInProgress.
 *  - "Restore purchases" means calling QueryPurchases for each type (the stores keep purchases on the server).
 *    On the App Store, a "Restore purchases" button calls UAppStoreExtensions::RestorePurchases first.
 *  - On platforms other than Android and iOS, every request ends with ModuleNotInstalled.
 */
UCLASS()
class ONESDK_API UOneSdkPurchase : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Public key setup - once before the first request. Calls after the first request, or a second call, log a warning and are ignored.
	 * Empty keys use the project settings. Store selection and log settings always come from the project settings.
	 */
	UFUNCTION(BlueprintCallable, Category = "ONEsdk|Purchase")
	static void Configure(const FOneSdkPurchaseConfig& Config);

	/**
	 * Unbinds now - requests in progress or waiting for the connection end once with ServiceUnavailable("disconnected by the app").
	 * The next request or Connect reconnects. Call it only when the app exits or no longer uses purchases (not every time the shop screen closes).
	 */
	UFUNCTION(BlueprintCallable, Category = "ONEsdk|Purchase")
	static void Disconnect();

	/** Store in use - in a build with both, the one chosen by settings or the installing store. None if no adapter */
	UFUNCTION(BlueprintPure, Category = "ONEsdk|Purchase")
	static EOneSdkStore GetActiveStore();

	/** Whether this build (Flavor) includes ONE store */
	UFUNCTION(BlueprintPure, Category = "ONEsdk|Purchase")
	static bool IsOneStoreIncluded();

	/** Whether this build (Flavor) includes Google Play */
	UFUNCTION(BlueprintPure, Category = "ONEsdk|Purchase")
	static bool IsGooglePlayIncluded();

	/** Whether this build includes the App Store - iOS builds */
	UFUNCTION(BlueprintPure, Category = "ONEsdk|Purchase")
	static bool IsAppStoreIncluded();

	/** Version of the native ONEsdk in this build - the version of the bundled ONEsdk iOS on iOS, the BOM version from the project settings elsewhere */
	UFUNCTION(BlueprintPure, Category = "ONEsdk")
	static FString GetSdkVersion();

	/** SDK verbose log - defaults to the project setting */
	UFUNCTION(BlueprintCallable, Category = "ONEsdk|Purchase")
	static void SetDebugLog(bool bEnabled);

	/** One-line description including the error code - for logs and error screens */
	UFUNCTION(BlueprintPure, Category = "ONEsdk|Purchase")
	static FString DescribePurchaseResult(const FOneSdkPurchaseResult& Result);

	/** Subscription management screen of the active store. Shows the subscription list when Purchase is empty. Only opens the screen - the SDK logs failures */
	UFUNCTION(BlueprintCallable, Category = "ONEsdk|Purchase")
	static void LaunchManageSubscription(const FOneSdkPurchaseData& Purchase);

	// =====================================================================
	// C++ API - Blueprints use the nodes in OneSdkPurchaseAsync.h
	// =====================================================================

	/** Signals that purchases are ready (optional). Ok right away when connected; joins the attempt when connecting */
	static void Connect(FOneSdkPurchaseCallback Callback);

	/** Query products - once per type */
	static void QueryProductDetails(const TArray<FString>& ProductIds, EOneSdkProductType Type, FOneSdkProductDetailsCallback Callback);

	/** Purchase screen - the result arrives once through the callback (not again through OnPurchasesUpdated) */
	static void Purchase(const FOneSdkPurchaseParams& Params, FOneSdkPurchaseCallback Callback);

	/** Confirm after granting - consumables (so they can be bought again). Consuming a subscription returns DeveloperError */
	static void Consume(const FOneSdkPurchaseData& Purchase, FOneSdkPurchaseCallback Callback);

	/** Confirm after granting - non-consumables and subscriptions */
	static void Acknowledge(const FOneSdkPurchaseData& Purchase, FOneSdkPurchaseCallback Callback);

	/** Unconfirmed and owned purchases - call at startup to process unconfirmed purchases. This is also "restore purchases" */
	static void QueryPurchases(EOneSdkProductType Type, FOneSdkPurchasesCallback Callback);

	/** Purchases completed outside the app or after pending - on the game thread, once per purchase. Purchases that arrive with no binding are dropped (QueryPurchases returns them again) */
	static FOneSdkPurchasesUpdated& OnPurchasesUpdated();
};

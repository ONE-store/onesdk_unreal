// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "OneSdkPurchaseTypes.generated.h"

/**
 * ONEsdk - store-neutral value and result types
 *
 * A purchase record is FOneSdkPurchaseData and a product is FOneSdkProductDetails.
 * Results carry both the status the app branches on (Status) and diagnostics (Store, Operation, StoreCode, StoreCodeName, Message, ErrorCode).
 */

/** Product type registered in the store. Whether it is consumable is up to the app (it picks Consume or Acknowledge) */
UENUM(BlueprintType)
enum class EOneSdkProductType : uint8
{
	InApp	UMETA(DisplayName = "INAPP"),
	Subs	UMETA(DisplayName = "SUBS"),
	/** ONE store legacy monthly subscription - only for products already registered (use SUBS for new ones). Other stores return FeatureNotSupported */
	Auto	UMETA(DisplayName = "AUTO (ONE store legacy)"),
};

/** Result status the app branches on - split only where "what the app should do" differs */
UENUM(BlueprintType)
enum class EOneSdkPurchaseStatus : uint8
{
	/** Success - use the value */
	Ok,
	/** The user closed the purchase screen - do nothing */
	UserCanceled,
	/** Already owned (including an unconfirmed consumable) - find it with QueryPurchases and confirm it */
	ItemAlreadyOwned,
	/** Tried to confirm a product that is not owned - query the purchases again */
	ItemNotOwned,
	/** Product not for sale - hide it in the shop */
	ItemUnavailable,
	/** Another purchase is in progress - ignore it and wait for the first purchase result (no error screen) */
	PurchaseInProgress,
	/** The store refused payment for this app or request - point to customer support, no retry button */
	PurchaseNotAllowed,
	/** Feature not supported by the store (subscriptions, AUTO, test environment, etc.) - hide that menu */
	FeatureNotSupported,
	/** Payment method problem - ask the user to check the payment method */
	PaymentFailed,
	/** Action needed in the store app (login, install, activation) - resolve it with the store extension and retry */
	StoreActionRequired,
	/** Network, store service, maintenance or timeout - retry later */
	ServiceUnavailable,
	/** Signature verification failed (when a public key is given) - do not grant */
	SignatureInvalid,
	/** Invalid argument, key or integration - Message has the cause */
	DeveloperError,
	/** Anything else (unknown cause) - retry later. If it repeats, report it with the diagnostics */
	Error,
	/** No store adapter in this build (Flavor or platform) - check the build configuration */
	ModuleNotInstalled,
	/** Not initialized - check the initialization order */
	NotInitialized,
};

UENUM(BlueprintType)
enum class EOneSdkPurchaseState : uint8
{
	/** Payment completed - if not yet confirmed, grant it, then Consume a consumable or Acknowledge anything else */
	Purchased,
	/** Payment not completed yet (Play) - do not grant. Purchased arrives through OnPurchasesUpdated when it completes */
	Pending,
	Canceled,
	Refunded,
};

/** Subscription replacement mode - same names as Play ReplacementMode. ChargeFullPrice is Play only */
UENUM(BlueprintType)
enum class EOneSdkReplacementMode : uint8
{
	WithTimeProration,
	ChargeProratedPrice,
	WithoutProration,
	Deferred,
	ChargeFullPrice,
};

/** Store */
UENUM(BlueprintType)
enum class EOneSdkStore : uint8
{
	None		UMETA(DisplayName = "None"),
	OneStore	UMETA(DisplayName = "ONE store"),
	GooglePlay	UMETA(DisplayName = "Google Play"),
	/** Apple App Store (StoreKit 2) - iOS builds */
	AppStore	UMETA(DisplayName = "App Store"),
};

/** Subscription terms - for shop text such as "4,900 KRW per month, 7 days free". Periods are ISO 8601 ("P1M", "P7D"), empty when absent */
USTRUCT(BlueprintType)
struct ONESDK_API FOneSdkSubscriptionDetails
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase")
	FString BillingPeriod;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase")
	FString FreeTrialPeriod;

	/** Introductory price - the ONE store "new subscriber discount price" */
	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase")
	FString IntroductoryPrice;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase")
	int64 IntroductoryPriceMicros = 0;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase")
	FString IntroductoryPricePeriod;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase")
	FString GracePeriod;
};

/** Product */
USTRUCT(BlueprintType)
struct ONESDK_API FOneSdkProductDetails
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase")
	FString ProductId;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase")
	EOneSdkProductType Type = EOneSdkProductType::InApp;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase")
	FString Title;

	/** Localized product description registered in the store - for the shop card. App Store and Google Play return it; ONE store has no description, so it is always empty there (and when none is registered) */
	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase")
	FString Description;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase")
	FString FormattedPrice;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase")
	int64 PriceMicros = 0;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase")
	FString CurrencyCode;

	/** False for INAPP */
	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase")
	bool bHasSubscription = false;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase")
	FOneSdkSubscriptionDetails Subscription;

	/** Raw data from the store - values not in the neutral model, such as subscription periods and promotions */
	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase")
	FString OriginalJson;
};

/** Purchase record */
USTRUCT(BlueprintType)
struct ONESDK_API FOneSdkPurchaseData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase")
	FString ProductId;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase")
	EOneSdkProductType ProductType = EOneSdkProductType::InApp;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase")
	FString PurchaseToken;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase")
	FString OrderId;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase")
	EOneSdkPurchaseState State = EOneSdkPurchaseState::Purchased;

	/** Whether it is confirmed (consumed or acknowledged) */
	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase")
	bool bIsConfirmed = false;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase")
	bool bIsAutoRenewing = false;

	/** Purchase time (ms, Unix epoch) */
	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase")
	int64 PurchaseTime = 0;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase")
	int32 Quantity = 1;

	/** Raw data and signature for server verification */
	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase")
	FString OriginalJson;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase")
	FString Signature;

	bool IsValid() const { return !PurchaseToken.IsEmpty(); }
};

/** ONE store purchase options - ignored by other stores (warning log) */
USTRUCT(BlueprintType)
struct ONESDK_API FOneStorePurchaseOptions
{
	GENERATED_BODY()

	/** Up to 200 bytes - returned as is in the receipt (read it with UOneStoreExtensions::DeveloperPayload) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ONEsdk|Purchase|ONE store")
	FString DeveloperPayload;

	/** Name shown on the payment screen */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ONEsdk|Purchase|ONE store")
	FString ProductName;

	/** Apply a promotion - works only together with the game user ID (different from the new subscriber discount price) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ONEsdk|Purchase|ONE store")
	bool bApplyPromotion = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ONEsdk|Purchase|ONE store", meta = (EditCondition = "bApplyPromotion"))
	FString PromotionGameUserId;
};

/** Google Play purchase options - ignored by other stores (warning log) */
USTRUCT(BlueprintType)
struct ONESDK_API FGooglePlayPurchaseOptions
{
	GENERATED_BODY()

	/** Up to 64 characters - obfuscated value that identifies the account */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ONEsdk|Purchase|Google Play")
	FString ObfuscatedAccountId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ONEsdk|Purchase|Google Play")
	FString ObfuscatedProfileId;

	/** Base plan ID from Play Console - required for subscriptions with more than one base plan (DeveloperError on a one-time product) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ONEsdk|Purchase|Google Play")
	FString BasePlanId;

	/** Purchase option ID from Play Console - for one-time products (DeveloperError on a subscription) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ONEsdk|Purchase|Google Play")
	FString PurchaseOptionId;

	/** Offer ID from Play Console - empty for the default offer */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ONEsdk|Purchase|Google Play")
	FString OfferId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ONEsdk|Purchase|Google Play")
	bool bOfferPersonalized = false;
};

/** App Store purchase options - ignored by other stores */
USTRUCT(BlueprintType)
struct ONESDK_API FAppStorePurchaseOptions
{
	GENERATED_BODY()

	/**
	 * UUID that identifies the account (StoreKit appAccountToken, e.g. "E621E1F8-C36C-495A-93FC-0C247A3E6E5F").
	 * Returned with the transaction - read it with UAppStoreExtensions::AppAccountToken. A value that is not a UUID returns DeveloperError
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ONEsdk|Purchase|App Store")
	FString AppAccountToken;

	/** Sandbox only - simulates Ask to Buy (the purchase stays Pending until it is approved) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ONEsdk|Purchase|App Store")
	bool bSimulatesAskToBuyInSandbox = false;
};

/** Purchase parameters - the neutral fields are only product, quantity, subscription replacement and store options */
USTRUCT(BlueprintType)
struct ONESDK_API FOneSdkPurchaseParams
{
	GENERATED_BODY()

	/** Product received from QueryProductDetails */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ONEsdk|Purchase")
	FOneSdkProductDetails Product;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ONEsdk|Purchase", meta = (ClampMin = "1"))
	int32 Quantity = 1;

	/** Replace an old subscription with this product */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ONEsdk|Purchase")
	bool bSubscriptionUpdate = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ONEsdk|Purchase", meta = (EditCondition = "bSubscriptionUpdate"))
	FOneSdkPurchaseData OldPurchase;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ONEsdk|Purchase", meta = (EditCondition = "bSubscriptionUpdate"))
	EOneSdkReplacementMode ReplacementMode = EOneSdkReplacementMode::WithTimeProration;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ONEsdk|Purchase")
	FOneStorePurchaseOptions OneStoreOptions;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ONEsdk|Purchase")
	FGooglePlayPurchaseOptions GooglePlayOptions;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ONEsdk|Purchase")
	FAppStorePurchaseOptions AppStoreOptions;
};

/** Result - Connect, Purchase, Consume, Acknowledge */
USTRUCT(BlueprintType)
struct ONESDK_API FOneSdkPurchaseResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase")
	EOneSdkPurchaseStatus Status = EOneSdkPurchaseStatus::Error;

	/** The purchase for Purchase, Consume and Acknowledge. Empty for Connect */
	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase")
	FOneSdkPurchaseData Purchase;

	/** "onestore" · "googleplay" · "appstore" ("onesdk" for results ONEsdk iOS made itself) */
	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase|Diagnostics")
	FString Store;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase|Diagnostics")
	FString Operation;

	/** Original store code. -1 for results created by the neutral layer */
	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase|Diagnostics")
	int32 StoreCode = 0;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase|Diagnostics")
	FString StoreCodeName;

	/** Original message from the store app (unchanged) */
	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase|Diagnostics")
	FString Message;

	/** Error code to quote in support inquiries - "ONESTORE-12", "GOOGLEPLAY-7", "ONESDK-PURCHASE_IN_PROGRESS". Empty on success */
	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase|Diagnostics")
	FString ErrorCode;

	/** Explanation of the store response code (what it means, what to check) - for logs and debug screens; branch on Status. Empty for success, cancel and results without a store code (ONEsdk rc.4+) */
	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase|Diagnostics")
	FString Hint;

	bool IsOk() const { return Status == EOneSdkPurchaseStatus::Ok; }
};

/** Result - QueryProductDetails */
USTRUCT(BlueprintType)
struct ONESDK_API FOneSdkProductDetailsResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase")
	EOneSdkPurchaseStatus Status = EOneSdkPurchaseStatus::Error;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase")
	TArray<FOneSdkProductDetails> ProductDetails;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase|Diagnostics")
	FString Store;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase|Diagnostics")
	FString Operation;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase|Diagnostics")
	int32 StoreCode = 0;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase|Diagnostics")
	FString StoreCodeName;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase|Diagnostics")
	FString Message;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase|Diagnostics")
	FString ErrorCode;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase|Diagnostics")
	FString Hint;

	bool IsOk() const { return Status == EOneSdkPurchaseStatus::Ok; }
};

/** Result - QueryPurchases, OnPurchasesUpdated */
USTRUCT(BlueprintType)
struct ONESDK_API FOneSdkPurchasesResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase")
	EOneSdkPurchaseStatus Status = EOneSdkPurchaseStatus::Error;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase")
	TArray<FOneSdkPurchaseData> Purchases;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase|Diagnostics")
	FString Store;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase|Diagnostics")
	FString Operation;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase|Diagnostics")
	int32 StoreCode = 0;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase|Diagnostics")
	FString StoreCodeName;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase|Diagnostics")
	FString Message;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase|Diagnostics")
	FString ErrorCode;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|Purchase|Diagnostics")
	FString Hint;

	bool IsOk() const { return Status == EOneSdkPurchaseStatus::Ok; }
};

/** Settings the app passes to Configure */
USTRUCT(BlueprintType)
struct ONESDK_API FOneSdkPurchaseConfig
{
	GENERATED_BODY()

	/** License key from the ONE store Developer Center - when set, the ONE store adapter verifies signatures (SHA512withRSA). Empty = OneStorePublicKey from the project settings */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ONEsdk|Purchase")
	FString OneStorePublicKey;

	/** Play Console "Base64-encoded RSA public key" - when set, the Play adapter verifies signatures on the device (SHA1withRSA). Not in the project settings; verification is usually done on the server */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ONEsdk|Purchase")
	FString GooglePlayPublicKey;
};

// Result of one call - exactly once, on the game thread
DECLARE_DELEGATE_OneParam(FOneSdkPurchaseCallback, const FOneSdkPurchaseResult& /*Result*/);
DECLARE_DELEGATE_OneParam(FOneSdkProductDetailsCallback, const FOneSdkProductDetailsResult& /*Result*/);
DECLARE_DELEGATE_OneParam(FOneSdkPurchasesCallback, const FOneSdkPurchasesResult& /*Result*/);

// Purchases completed outside the app or after pending - once per such purchase
DECLARE_MULTICAST_DELEGATE_OneParam(FOneSdkPurchasesUpdated, const FOneSdkPurchasesResult& /*Result*/);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOneSdkPurchasesUpdatedDynamic, const FOneSdkPurchasesResult&, Result);

// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "ONEstoreOnlineTypes.generated.h"

/**
 * ONE store product type. Numeric values are shared with ONEstoreStoreHelper.java (TYPE_*) and
 * must not change. The SDK's own string constants never cross the JNI boundary.
 */
UENUM(BlueprintType)
enum class EONEstoreProductType : uint8
{
	Unknown      = 0 UMETA(DisplayName = "Unknown"),
	InApp        = 1 UMETA(DisplayName = "In-App (Managed)"),
	Subscription = 2 UMETA(DisplayName = "Subscription"),
	Auto         = 3 UMETA(DisplayName = "Auto (Monthly, Deprecated)")
};

/** Result of StoreEnvironment.getStoreType(): which market installed the app. */
UENUM(BlueprintType)
enum class EONEstoreStoreType : uint8
{
	Unknown  = 0 UMETA(DisplayName = "Unknown"),
	ONEstore = 1 UMETA(DisplayName = "ONE store"),
	Vending  = 2 UMETA(DisplayName = "Google Play"),
	Etc      = 3 UMETA(DisplayName = "Other")
};

/** PurchaseData.purchaseState as reported by the SDK (PurchaseData.PurchaseState: PURCHASED 0, CANCEL 1, REFUND 2). ONE store has no pending state. */
UENUM(BlueprintType)
enum class EONEstorePurchaseState : uint8
{
	Purchased   = 0,
	Canceled    = 1,
	Refunded    = 2,
	/** No purchase data, or a value the SDK does not define */
	Unspecified = 255
};

/** Action for the deprecated AUTO (monthly recurring) product type. */
UENUM(BlueprintType)
enum class EONEstoreRecurringAction : uint8
{
	Cancel     = 0,
	Reactivate = 1
};

/** ONE store SDK Logger level. Converted to android.util.Log priorities (2..6) by ONEstore::LogLevelToAndroidPriority(). */
UENUM(BlueprintType)
enum class EONEstoreLogLevel : uint8
{
	Verbose = 0,
	Debug   = 1,
	Info    = 2,
	Warn    = 3,
	Error   = 4
};

/** Outcome of an app license check (ONE store App License Checker). Numeric values are shared with ONEstoreLicenseHelper.java STATUS_*. */
UENUM(BlueprintType)
enum class EONEstoreLicenseStatus : uint8
{
	Unknown = 0 UMETA(DisplayName = "Not checked"),
	Granted = 1,
	Denied  = 2,
	Error   = 3
};

/** What ONEstoreStoreHelper.finalizePurchase() actually did. Shared with Java KIND_*. */
enum class EONEstoreFinalizeKind : uint8
{
	Consume             = 0,
	Acknowledge         = 1,
	AlreadyAcknowledged = 2
};

/** Which UI flow completed in nativeFlowResponse(). Shared with Java FLOW_*. */
enum class EONEstoreFlowKind : uint8
{
	Login  = 0,
	Update = 1
};

/**
 * ONE store IAP SDK response codes (IapResult.getResponseCode()) plus plugin-defined negative
 * codes that the SDK never returns. Blueprints receive these as int32.
 */
enum class EONEstoreResponseCode : int32
{
	Ok                  = 0,
	UserCanceled        = 1,
	ServiceUnavailable  = 2,
	BillingUnavailable  = 3,
	ItemUnavailable     = 4,
	DeveloperError      = 5,
	Error               = 6,
	ItemAlreadyOwned    = 7,
	ItemNotOwned        = 8,
	Fail                = 9,
	NeedLogin           = 10,
	NeedUpdate          = 11,
	SecurityError       = 12,
	BlockedApp          = 13,
	ServiceDisconnected = 1007,
	ServiceTimeout      = 1009,
	EmergencyError      = 99999,

	// --- plugin-defined (Java side) ---
	PluginNotInitialized = -100,
	PluginNotFound       = -101,
	PluginTypeUnresolved = -102,
	PluginException      = -103,

	// --- plugin-defined (C++ side) ---
	PluginNotConnected    = -110,
	PluginConnectTimeout  = -111,
	PluginLaunchFailed    = -112,
	PluginNotAvailable    = -113,
	PluginAlreadyPending  = -114,
	PluginInvalidParams   = -115,
	PluginCheckoutTimeout = -116,
	PluginLicenseDisabled = -120,
	PluginLicenseUnavailable = -121,
	PluginLicenseTimeout  = -122
};

ONESTOREONLINECOMMON_API const TCHAR* LexToString(EONEstoreResponseCode Code);

namespace ONEstore
{
	/** Canonical product-type strings used in FOnlineStoreOffer::DynamicFields["ProductType"] and receipt ValidationInfo. */
	ONESTOREONLINECOMMON_API const TCHAR* ProductTypeToString(EONEstoreProductType Type);
	ONESTOREONLINECOMMON_API EONEstoreProductType ProductTypeFromString(const FString& Str);
	ONESTOREONLINECOMMON_API EONEstoreProductType ProductTypeFromInt(int32 Value);
	ONESTOREONLINECOMMON_API EONEstoreStoreType StoreTypeFromInt(int32 Value);

	/** android.util.Log priority (VERBOSE=2 .. ERROR=6) expected by com.gaa.sdk.base.Logger.setLogLevel(). */
	ONESTOREONLINECOMMON_API int32 LogLevelToAndroidPriority(EONEstoreLogLevel Level);

	/** "onestore.<code>" — the value placed in FOnlineError::ErrorRaw. */
	ONESTOREONLINECOMMON_API FString MakeErrorRaw(int32 Code);

	/** Human-readable description for logs and sample UIs, e.g. "RESULT_NEED_LOGIN(10)". */
	ONESTOREONLINECOMMON_API FString DescribeResponseCode(int32 Code);

	inline bool IsSuccess(int32 Code) { return Code == static_cast<int32>(EONEstoreResponseCode::Ok); }

	/** DynamicFields / ValidationInfo keys. */
	namespace Keys
	{
		inline const TCHAR* const ProductType       = TEXT("ProductType");
		inline const TCHAR* const PriceAmountMicros = TEXT("PriceAmountMicros");
		inline const TCHAR* const OriginalJson      = TEXT("OriginalJson");
	}

	/** IOnlineEntitlements representation of the app license (see FOnlineEntitlementsONEstore). */
	namespace License
	{
		inline const TCHAR* const Namespace     = TEXT("onestore");
		inline const TCHAR* const EntitlementId = TEXT("app-license");
		inline const TCHAR* const StatusGranted = TEXT("granted");
		inline const TCHAR* const AttrLicense   = TEXT("license");
		inline const TCHAR* const AttrSignature = TEXT("signature");
		inline const TCHAR* const AttrStrict    = TEXT("strict");
		inline const TCHAR* const AttrCheckedAt = TEXT("checkedAt");
	}

	/** Error codes the engine's PurchaseStatusFromOnlineError() string-matches. Reuse verbatim. */
	namespace EngineErrorCodes
	{
		inline const TCHAR* const Failure         = TEXT("com.epicgames.purchase.failure");
		inline const TCHAR* const UserCancelled   = TEXT("com.epicgames.catalog_helper.user_cancelled");
		inline const TCHAR* const Deferred        = TEXT("com.epicgames.purchase.deferred");
		inline const TCHAR* const Invalid         = TEXT("com.epicgames.purchase.invalid");
		inline const TCHAR* const UnexpectedState = TEXT("com.epicgames.purchase.unexpected_state");
	}
}

/**
 * Result of an App License Checker query. Granted results carry the raw license and its signature so a
 * server can verify them with the Developer Center public key; the plugin does not verify locally.
 */
USTRUCT(BlueprintType)
struct ONESTOREONLINECOMMON_API FONEstoreAppLicense
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ONE store")
	EONEstoreLicenseStatus Status = EONEstoreLicenseStatus::Unknown;

	/** True when the result came from strictQueryLicense() (server round trip, no SDK cache). */
	UPROPERTY(BlueprintReadOnly, Category = "ONE store")
	bool bStrict = false;

	/** Package name the license was checked for. */
	UPROPERTY(BlueprintReadOnly, Category = "ONE store")
	FString PackageName;

	/** Raw license string from granted(). */
	UPROPERTY(BlueprintReadOnly, Category = "ONE store")
	FString License;

	/** Signature over License. */
	UPROPERTY(BlueprintReadOnly, Category = "ONE store")
	FString Signature;

	/** ALC error code from error(), or a plugin code (< 0). 0 unless Status == Error. */
	UPROPERTY(BlueprintReadOnly, Category = "ONE store")
	int32 ErrorCode = 0;

	UPROPERTY(BlueprintReadOnly, Category = "ONE store")
	FString ErrorMessage;

	/** UTC time the result arrived; default when never checked. */
	UPROPERTY(BlueprintReadOnly, Category = "ONE store")
	FDateTime CheckedAt;

	bool IsGranted() const { return Status == EONEstoreLicenseStatus::Granted; }
	bool WasChecked() const { return Status != EONEstoreLicenseStatus::Unknown; }
	FString ToDebugString() const;
};

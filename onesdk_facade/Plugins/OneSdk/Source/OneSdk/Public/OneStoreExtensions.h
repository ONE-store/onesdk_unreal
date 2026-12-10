// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "OneSdkPurchaseTypes.h"
#include "OneStoreExtensions.generated.h"

/**
 * ONE store extensions - the Unreal version of OneStoreExtensions
 *
 * Features only ONE store has (subscription management, monthly plans, store codes, ONE store app login, install/update, installer store, license)
 * are exposed here instead of the common API. The types exist in every build, so the same game code compiles for every Flavor;
 * in builds or runs that do not use the ONE store adapter, IsAvailable() is false and calls end with DeveloperError.
 *
 *   if (UOneStoreExtensions::IsAvailable())          // Java: storeExtensions(OneStoreExtensions.class) != null
 *   {
 *       UOneStoreExtensions::QueryLicense(Key, …);
 *   }
 */

/** Result status of ONE store app features (login, install/update) */
UENUM(BlueprintType)
enum class EOneStoreStatus : uint8
{
	Ok,
	UserCanceled,
	StoreActionRequired,
	ServiceUnavailable,
	DeveloperError,
	Error,
};

/** License (ALC) result status */
UENUM(BlueprintType)
enum class EOneStoreLicenseStatus : uint8
{
	/** Licensed (or a valid cache - QueryLicense only). Verify License and Signature on your server if needed */
	Licensed,
	/** Not licensed, or signature verification failed (2002 - wrong key or not purchased). Guide the user to purchase or limit features */
	NotLicensed,
	/** The user closed the login or install screen shown by ALC. Leave room to retry */
	UserCanceled,
	/** ONE store app disabled (1010), ALC not supported by this version (3), login required (10), or update required (11) */
	StoreActionRequired,
	/** Network or service error, or timeout (and no cache). Retry later */
	ServiceUnavailable,
	/** No key, invalid argument, or called in the background (2104). Fix the integration */
	DeveloperError,
	Error,
};

/** Store that installed the app - same order as the ONE store SDK StoreEnvironment.StoreType */
UENUM(BlueprintType)
enum class EOneStoreStoreType : uint8
{
	Unknown,
	OneStore	UMETA(DisplayName = "ONE store"),
	Vending		UMETA(DisplayName = "Google Play (vending)"),
	Etc,
};

UENUM(BlueprintType)
enum class EOneStoreRecurringAction : uint8
{
	/** Schedule cancellation */
	Cancel,
	/** Undo the scheduled cancellation (resume) */
	Reactivate,
};

/** ONE store response codes that arrive with StoreActionRequired and that a ONE store flow can resolve (UOneStoreExtensions::ResolveStoreAction) */
namespace OneStoreStoreCode
{
	/** RESULT_NEED_LOGIN - ONE store app login (LaunchSignInFlow) */
	inline constexpr int32 NeedLogin = 10;
	/** RESULT_NEED_UPDATE - ONE store service update (LaunchUpdateOrInstallFlow) */
	inline constexpr int32 NeedUpdate = 11;
	/** ERROR_CLIENT_NOT_ENABLED - ONE store service disabled or not installed (LaunchUpdateOrInstallFlow) */
	inline constexpr int32 ClientNotEnabled = 1010;
}

/** Result of a ONE store app feature - diagnostics follow the same rules as purchases */
USTRUCT(BlueprintType)
struct ONESDK_API FOneStoreResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|ONE store")
	EOneStoreStatus Status = EOneStoreStatus::Error;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|ONE store|Diagnostics")
	FString Operation;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|ONE store|Diagnostics")
	int32 StoreCode = 0;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|ONE store|Diagnostics")
	FString StoreCodeName;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|ONE store|Diagnostics")
	FString Message;

	/** "ONESTORE-<code>" or "ONESDK-<status>". Empty on success */
	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|ONE store|Diagnostics")
	FString ErrorCode;

	bool IsOk() const { return Status == EOneStoreStatus::Ok; }
};

/** License result */
USTRUCT(BlueprintType)
struct ONESDK_API FOneStoreLicenseResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|ONE store")
	EOneStoreLicenseStatus Status = EOneStoreLicenseStatus::Error;

	/** Raw data for server-side verification */
	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|ONE store")
	FString License;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|ONE store")
	FString Signature;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|ONE store|Diagnostics")
	FString Operation;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|ONE store|Diagnostics")
	int32 StoreCode = 0;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|ONE store|Diagnostics")
	FString StoreCodeName;

	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|ONE store|Diagnostics")
	FString Message;

	/** "ONESTORE-ALC-<code>" or "ONESDK-<status>". Empty when licensed or not licensed */
	UPROPERTY(BlueprintReadOnly, Category = "ONEsdk|ONE store|Diagnostics")
	FString ErrorCode;
};

DECLARE_DELEGATE_OneParam(FOneStoreCallback, const FOneStoreResult& /*Result*/);
DECLARE_DELEGATE_OneParam(FOneStoreLicenseCallback, const FOneStoreLicenseResult& /*Result*/);
DECLARE_DELEGATE_TwoParams(FOneStoreStoreCodeCallback, const FOneSdkPurchaseResult& /*Result*/, const FString& /*StoreCode*/);

UCLASS()
class ONESDK_API UOneStoreExtensions : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Whether ONE store extensions are available - ONE store is in the build and is the active store */
	UFUNCTION(BlueprintPure, Category = "ONEsdk|ONE store")
	static bool IsAvailable();

	/** Developer payload sent with the purchase (from the original JSON). Empty if none */
	UFUNCTION(BlueprintPure, Category = "ONEsdk|ONE store")
	static FString DeveloperPayload(const FOneSdkPurchaseData& Purchase);

	/** Installer store - from the installer name (OneStore in ONE store developer mode). Without ONE store in the build, only the installer name is used */
	UFUNCTION(BlueprintPure, Category = "ONEsdk|ONE store")
	static EOneStoreStoreType GetStoreType();

	/** Schedule or undo cancellation of a monthly plan (AUTO). DeveloperError for non-AUTO purchases */
	static void ManageRecurringProduct(const FOneSdkPurchaseData& AutoPurchase, EOneStoreRecurringAction Action, FOneSdkPurchaseCallback Callback);

	/** Market code for the S2S API */
	static void FetchStoreCode(FOneStoreStoreCodeCallback Callback);

	/** ONE store app login - when you get StoreActionRequired with StoreCode 10. Retry the request on success */
	static void LaunchSignInFlow(FOneStoreCallback Callback);

	/** Install or update the ONE store service - when you get StoreActionRequired with StoreCode 11 or 1010. Connect again on success */
	static void LaunchUpdateOrInstallFlow(FOneStoreCallback Callback);

	/** Whether ResolveStoreAction has a flow for this StoreActionRequired code - 10 (login), 11 (update), 1010 (service disabled or not installed) */
	UFUNCTION(BlueprintPure, Category = "ONEsdk|ONE store")
	static bool CanResolveStoreAction(int32 StoreCode);

	/**
	 * Resolves StoreActionRequired with the matching ONE store flow - login for 10, install/update for 11 and 1010.
	 * Works for purchase and license results alike. Retry the request on Ok. Any other code ends with DeveloperError.
	 */
	static void ResolveStoreAction(int32 StoreCode, FOneStoreCallback Callback);

	/**
	 * License check - allows a valid cache for offline users (ALC Flexible). A key is required (empty = the ONE store key in Project Settings).
	 * Note: ALC 2.2.1 blocks the main thread for up to 10 seconds during the check. Call it while loading, before the first screen.
	 */
	static void QueryLicense(const FString& PublicKey, FOneStoreLicenseCallback Callback);

	/** License check - asks the server every time (ALC Strict). Fails when the server is unreachable */
	static void StrictQueryLicense(const FString& PublicKey, FOneStoreLicenseCallback Callback);
};

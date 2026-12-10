// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ONEstoreOnlineTypes.h"
#include "ONEstoreOnlineFunctionLibrary.generated.h"

/**
 * Blueprint access to ONE store-specific features. Everything standard (offers, checkout, finalize,
 * receipts) goes through the engine's own In-App Purchase nodes; these cover only what the
 * Online Subsystem interfaces do not model.
 */
UCLASS()
class ONESTOREONLINECOMMON_API UONEstoreOnlineFunctionLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** True when the ONE store online subsystem is running on this platform. */
	UFUNCTION(BlueprintPure, Category = "Online|ONE store", meta = (DisplayName = "Is ONEstore Available"))
	static bool IsONEstoreAvailable();

	/** True when the PurchaseClient is connected to the ONE store service. */
	UFUNCTION(BlueprintPure, Category = "Online|ONE store", meta = (DisplayName = "Is ONEstore Ready"))
	static bool IsONEstoreReady();

	/** Which market installed this app (works before connecting). Unknown when unavailable. */
	UFUNCTION(BlueprintPure, Category = "Online|ONE store", meta = (DisplayName = "Get ONEstore Store Type"))
	static EONEstoreStoreType GetONEstoreStoreType();

	/** Cached storeCode from getStoreInfo(); empty until fetched. */
	UFUNCTION(BlueprintPure, Category = "Online|ONE store", meta = (DisplayName = "Get ONEstore Cached Store Code"))
	static FString GetONEstoreCachedStoreCode();

	/** Open the ONE store subscription management screen. Empty token shows all subscriptions. */
	UFUNCTION(BlueprintCallable, Category = "Online|ONE store", meta = (DisplayName = "Launch ONEstore Manage Subscription"))
	static bool LaunchONEstoreManageSubscription(const FString& PurchaseToken);

	/** Change the ONE store SDK log level at runtime (non-shipping). */
	UFUNCTION(BlueprintCallable, Category = "Online|ONE store", meta = (DisplayName = "Set ONEstore Log Level"))
	static bool SetONEstoreLogLevel(EONEstoreLogLevel Level);

	/** True when the app license check (ALC) is packaged into this build and bound. */
	UFUNCTION(BlueprintPure, Category = "Online|ONE store|App License", meta = (DisplayName = "Is ONEstore App License Check Enabled"))
	static bool IsONEstoreAppLicenseCheckEnabled();

	/** Last app license result; Status is "Not checked" before the first Check ONEstore App License. */
	UFUNCTION(BlueprintPure, Category = "Online|ONE store|App License", meta = (DisplayName = "Get ONEstore Cached App License"))
	static FONEstoreAppLicense GetONEstoreCachedAppLicense();

	/** "RESULT_NEED_LOGIN(10)" style description of a ONE store response code (e.g. parsed from FOnlineError::ErrorRaw). */
	UFUNCTION(BlueprintPure, Category = "Online|ONE store", meta = (DisplayName = "Describe ONEstore Response Code"))
	static FString DescribeONEstoreResponseCode(int32 ResponseCode);

	/** Parse "onestore.<code>" (FOnlineError::ErrorRaw). Returns false when the string is not a ONE store code. */
	UFUNCTION(BlueprintPure, Category = "Online|ONE store", meta = (DisplayName = "Parse ONEstore Error Raw"))
	static bool ParseONEstoreErrorRaw(const FString& ErrorRaw, int32& OutResponseCode);
};

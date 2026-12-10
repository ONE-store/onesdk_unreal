// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintAsyncActionBase.h"
#include "ONEstoreOnlineTypes.h"
#include "ONEstoreAsyncActions.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FONEstoreStoreInfoPin, const FString&, StoreCode);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FONEstoreDonePin);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FONEstoreFailurePin, int32, ResponseCode, const FString&, Message);

/** getStoreInfoAsync() - returns the market code used by the ONE store server-to-server API. */
UCLASS(meta = (BlueprintInternalUseOnly = "true"))
class ONESTOREONLINECOMMON_API UONEstoreAsyncAction_QueryStoreInfo : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable)
	FONEstoreStoreInfoPin OnSuccess;

	UPROPERTY(BlueprintAssignable)
	FONEstoreFailurePin OnFailure;

	UFUNCTION(BlueprintCallable, Category = "Online|ONE store", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Query ONEstore Store Info"))
	static UONEstoreAsyncAction_QueryStoreInfo* QueryStoreInfo(UObject* WorldContextObject);

	virtual void Activate() override;

private:
	void HandleComplete(int32 Code, const FString& Message, const FString& StoreCode);
};

/** launchUpdateOrInstallFlow() - asks the user to install or update the ONE store service app. */
UCLASS(meta = (BlueprintInternalUseOnly = "true"))
class ONESTOREONLINECOMMON_API UONEstoreAsyncAction_LaunchUpdateOrInstall : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable)
	FONEstoreDonePin OnSuccess;

	UPROPERTY(BlueprintAssignable)
	FONEstoreFailurePin OnFailure;

	UFUNCTION(BlueprintCallable, Category = "Online|ONE store", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Launch ONEstore Update Or Install"))
	static UONEstoreAsyncAction_LaunchUpdateOrInstall* LaunchUpdateOrInstall(UObject* WorldContextObject);

	virtual void Activate() override;

private:
	void HandleComplete(int32 Code, const FString& Message);
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FONEstoreAppLicensePin, const FONEstoreAppLicense&, License);

/** AppLicenseChecker.queryLicense() / strictQueryLicense() - is this copy of the app licensed to the ONE store user? */
UCLASS(meta = (BlueprintInternalUseOnly = "true"))
class ONESTOREONLINECOMMON_API UONEstoreAsyncAction_CheckAppLicense : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	/** License granted; License / Signature carry the raw values for server-side verification. */
	UPROPERTY(BlueprintAssignable)
	FONEstoreAppLicensePin OnGranted;

	/** ONE store answered: this user does not own the app. */
	UPROPERTY(BlueprintAssignable)
	FONEstoreAppLicensePin OnDenied;

	/** SDK or plugin error (ResponseCode < 0 = plugin, otherwise the ALC error code). */
	UPROPERTY(BlueprintAssignable)
	FONEstoreFailurePin OnFailure;

	/**
	 * @param bStrict        strictQueryLicense(): server round trip every time (no SDK cache)
	 * @param bForceRefresh  ignore a granted result the plugin cached (10 minutes)
	 */
	UFUNCTION(BlueprintCallable, Category = "Online|ONE store|App License", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Check ONEstore App License"))
	static UONEstoreAsyncAction_CheckAppLicense* CheckAppLicense(UObject* WorldContextObject, bool bStrict = false, bool bForceRefresh = false);

	virtual void Activate() override;

private:
	void HandleComplete(const FONEstoreAppLicense& License);

	bool bStrictRequested = false;
	bool bForceRefreshRequested = false;
};

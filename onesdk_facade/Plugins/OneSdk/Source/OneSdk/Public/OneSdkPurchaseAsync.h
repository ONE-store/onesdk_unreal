// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintAsyncActionBase.h"
#include "OneSdkPurchaseTypes.h"
#include "OneStoreExtensions.h"
#include "OneSdkPurchaseAsync.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOneSdkPurchaseResultPin, const FOneSdkPurchaseResult&, Result);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOneSdkProductDetailsResultPin, const FOneSdkProductDetailsResult&, Result);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOneSdkPurchasesResultPin, const FOneSdkPurchasesResult&, Result);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOneStoreResultPin, const FOneStoreResult&, Result);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOneStoreLicenseResultPin, const FOneStoreLicenseResult&, Result);

/** Connect, Purchase, Consume, Acknowledge, ManageRecurringProduct - the result fires once as OnSuccess (Ok) or OnFailure */
UCLASS()
class ONESDK_API UOneSdkPurchaseAsyncAction : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable)
	FOneSdkPurchaseResultPin OnSuccess;

	UPROPERTY(BlueprintAssignable)
	FOneSdkPurchaseResultPin OnFailure;

	/** Signals that purchases are ready (optional) - on StoreActionRequired, resolve it with the ONE store extension and retry */
	UFUNCTION(BlueprintCallable, Category = "ONEsdk|Purchase", meta = (BlueprintInternalUseOnly = "true", DisplayName = "Connect"))
	static UOneSdkPurchaseAsyncAction* Connect();

	/** Purchase screen - calling again while in progress returns PurchaseInProgress */
	UFUNCTION(BlueprintCallable, Category = "ONEsdk|Purchase", meta = (BlueprintInternalUseOnly = "true", DisplayName = "Purchase"))
	static UOneSdkPurchaseAsyncAction* Purchase(const FOneSdkPurchaseParams& Params);

	/** Confirm after granting - consumables */
	UFUNCTION(BlueprintCallable, Category = "ONEsdk|Purchase", meta = (BlueprintInternalUseOnly = "true", DisplayName = "Consume"))
	static UOneSdkPurchaseAsyncAction* Consume(const FOneSdkPurchaseData& PurchaseData);

	/** Confirm after granting - non-consumables and subscriptions */
	UFUNCTION(BlueprintCallable, Category = "ONEsdk|Purchase", meta = (BlueprintInternalUseOnly = "true", DisplayName = "Acknowledge"))
	static UOneSdkPurchaseAsyncAction* Acknowledge(const FOneSdkPurchaseData& PurchaseData);

	/** Schedule cancellation of, or resume, a ONE store monthly subscription (AUTO) */
	UFUNCTION(BlueprintCallable, Category = "ONEsdk|ONE store", meta = (BlueprintInternalUseOnly = "true", DisplayName = "Manage Recurring Product (ONE store)"))
	static UOneSdkPurchaseAsyncAction* ManageRecurringProduct(const FOneSdkPurchaseData& AutoPurchase, EOneStoreRecurringAction Action);

	virtual void Activate() override;

private:
	TFunction<void(FOneSdkPurchaseCallback)> Start;
	void Finish(const FOneSdkPurchaseResult& Result);
};

UCLASS()
class ONESDK_API UOneSdkQueryProductDetailsAsyncAction : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable)
	FOneSdkProductDetailsResultPin OnSuccess;

	UPROPERTY(BlueprintAssignable)
	FOneSdkProductDetailsResultPin OnFailure;

	/** Query products - once per type */
	UFUNCTION(BlueprintCallable, Category = "ONEsdk|Purchase", meta = (BlueprintInternalUseOnly = "true", DisplayName = "Query Product Details"))
	static UOneSdkQueryProductDetailsAsyncAction* QueryProductDetails(const TArray<FString>& ProductIds, EOneSdkProductType Type);

	virtual void Activate() override;

private:
	TArray<FString> ProductIds;
	EOneSdkProductType Type = EOneSdkProductType::InApp;
};

UCLASS()
class ONESDK_API UOneSdkQueryPurchasesAsyncAction : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable)
	FOneSdkPurchasesResultPin OnSuccess;

	UPROPERTY(BlueprintAssignable)
	FOneSdkPurchasesResultPin OnFailure;

	/** Unconfirmed and owned purchases - at startup and for "restore purchases" */
	UFUNCTION(BlueprintCallable, Category = "ONEsdk|Purchase", meta = (BlueprintInternalUseOnly = "true", DisplayName = "Query Purchases"))
	static UOneSdkQueryPurchasesAsyncAction* QueryPurchases(EOneSdkProductType Type);

	virtual void Activate() override;

private:
	EOneSdkProductType Type = EOneSdkProductType::InApp;
};

/** ONE store app login and install/update */
UCLASS()
class ONESDK_API UOneStoreFlowAsyncAction : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable)
	FOneStoreResultPin OnSuccess;

	UPROPERTY(BlueprintAssignable)
	FOneStoreResultPin OnFailure;

	/** ONE store app login - StoreActionRequired with StoreCode 10 */
	UFUNCTION(BlueprintCallable, Category = "ONEsdk|ONE store", meta = (BlueprintInternalUseOnly = "true", DisplayName = "Launch Sign In Flow (ONE store)"))
	static UOneStoreFlowAsyncAction* LaunchSignInFlow();

	/** Install or update the ONE store service - StoreActionRequired with StoreCode 11 or 1010 */
	UFUNCTION(BlueprintCallable, Category = "ONEsdk|ONE store", meta = (BlueprintInternalUseOnly = "true", DisplayName = "Launch Update Or Install Flow (ONE store)"))
	static UOneStoreFlowAsyncAction* LaunchUpdateOrInstallFlow();

	/** Resolves StoreActionRequired with the matching flow - login for 10, install/update for 11 and 1010. Other codes fail with DeveloperError */
	UFUNCTION(BlueprintCallable, Category = "ONEsdk|ONE store", meta = (BlueprintInternalUseOnly = "true", DisplayName = "Resolve Store Action (ONE store)"))
	static UOneStoreFlowAsyncAction* ResolveStoreAction(int32 StoreCode);

	virtual void Activate() override;

private:
	TFunction<void(FOneStoreCallback)> Start;
};

/** ONE store license (ALC) */
UCLASS()
class ONESDK_API UOneStoreLicenseAsyncAction : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	/** Licensed */
	UPROPERTY(BlueprintAssignable)
	FOneStoreLicenseResultPin OnLicensed;

	/** NotLicensed or error - branch on Result.Status */
	UPROPERTY(BlueprintAssignable)
	FOneStoreLicenseResultPin OnNotLicensed;

	/** License check that allows the cache. Empty PublicKey = the ONE store key from the project settings */
	UFUNCTION(BlueprintCallable, Category = "ONEsdk|ONE store", meta = (BlueprintInternalUseOnly = "true", DisplayName = "Query License (ONE store)"))
	static UOneStoreLicenseAsyncAction* QueryLicense(const FString& PublicKey, bool bStrict);

	virtual void Activate() override;

private:
	FString PublicKey;
	bool bStrict = false;
};

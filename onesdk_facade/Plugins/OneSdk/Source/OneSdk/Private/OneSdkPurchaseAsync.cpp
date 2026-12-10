// Copyright One store Co., Ltd.

#include "OneSdkPurchaseAsync.h"
#include "OneSdkPurchase.h"

// ── Single result (FOneSdkPurchaseResult) ─────────────────────

UOneSdkPurchaseAsyncAction* UOneSdkPurchaseAsyncAction::Connect()
{
	UOneSdkPurchaseAsyncAction* Node = NewObject<UOneSdkPurchaseAsyncAction>();
	Node->Start = [](FOneSdkPurchaseCallback Done) { UOneSdkPurchase::Connect(Done); };
	return Node;
}

UOneSdkPurchaseAsyncAction* UOneSdkPurchaseAsyncAction::Purchase(const FOneSdkPurchaseParams& Params)
{
	UOneSdkPurchaseAsyncAction* Node = NewObject<UOneSdkPurchaseAsyncAction>();
	Node->Start = [Params](FOneSdkPurchaseCallback Done) { UOneSdkPurchase::Purchase(Params, Done); };
	return Node;
}

UOneSdkPurchaseAsyncAction* UOneSdkPurchaseAsyncAction::Consume(const FOneSdkPurchaseData& PurchaseData)
{
	UOneSdkPurchaseAsyncAction* Node = NewObject<UOneSdkPurchaseAsyncAction>();
	Node->Start = [PurchaseData](FOneSdkPurchaseCallback Done) { UOneSdkPurchase::Consume(PurchaseData, Done); };
	return Node;
}

UOneSdkPurchaseAsyncAction* UOneSdkPurchaseAsyncAction::Acknowledge(const FOneSdkPurchaseData& PurchaseData)
{
	UOneSdkPurchaseAsyncAction* Node = NewObject<UOneSdkPurchaseAsyncAction>();
	Node->Start = [PurchaseData](FOneSdkPurchaseCallback Done) { UOneSdkPurchase::Acknowledge(PurchaseData, Done); };
	return Node;
}

UOneSdkPurchaseAsyncAction* UOneSdkPurchaseAsyncAction::ManageRecurringProduct(const FOneSdkPurchaseData& AutoPurchase, EOneStoreRecurringAction Action)
{
	UOneSdkPurchaseAsyncAction* Node = NewObject<UOneSdkPurchaseAsyncAction>();
	Node->Start = [AutoPurchase, Action](FOneSdkPurchaseCallback Done) { UOneStoreExtensions::ManageRecurringProduct(AutoPurchase, Action, Done); };
	return Node;
}

void UOneSdkPurchaseAsyncAction::Activate()
{
	// Keep it from being garbage collected until the result arrives - RemoveFromRoot afterwards
	AddToRoot();
	Start(FOneSdkPurchaseCallback::CreateUObject(this, &UOneSdkPurchaseAsyncAction::Finish));
}

void UOneSdkPurchaseAsyncAction::Finish(const FOneSdkPurchaseResult& Result)
{
	if (Result.IsOk())
	{
		OnSuccess.Broadcast(Result);
	}
	else
	{
		OnFailure.Broadcast(Result);
	}
	RemoveFromRoot();
	SetReadyToDestroy();
}

// ── Product query ─────────────────────────────────────────

UOneSdkQueryProductDetailsAsyncAction* UOneSdkQueryProductDetailsAsyncAction::QueryProductDetails(const TArray<FString>& ProductIds, EOneSdkProductType Type)
{
	UOneSdkQueryProductDetailsAsyncAction* Node = NewObject<UOneSdkQueryProductDetailsAsyncAction>();
	Node->ProductIds = ProductIds;
	Node->Type = Type;
	return Node;
}

void UOneSdkQueryProductDetailsAsyncAction::Activate()
{
	AddToRoot();
	UOneSdkPurchase::QueryProductDetails(ProductIds, Type, FOneSdkProductDetailsCallback::CreateWeakLambda(this, [this](const FOneSdkProductDetailsResult& Result)
	{
		(Result.IsOk() ? OnSuccess : OnFailure).Broadcast(Result);
		RemoveFromRoot();
		SetReadyToDestroy();
	}));
}

// ── Purchase query ────────────────────────────────────────

UOneSdkQueryPurchasesAsyncAction* UOneSdkQueryPurchasesAsyncAction::QueryPurchases(EOneSdkProductType Type)
{
	UOneSdkQueryPurchasesAsyncAction* Node = NewObject<UOneSdkQueryPurchasesAsyncAction>();
	Node->Type = Type;
	return Node;
}

void UOneSdkQueryPurchasesAsyncAction::Activate()
{
	AddToRoot();
	UOneSdkPurchase::QueryPurchases(Type, FOneSdkPurchasesCallback::CreateWeakLambda(this, [this](const FOneSdkPurchasesResult& Result)
	{
		(Result.IsOk() ? OnSuccess : OnFailure).Broadcast(Result);
		RemoveFromRoot();
		SetReadyToDestroy();
	}));
}

// ── ONE store app login and install/update ─────────────────

UOneStoreFlowAsyncAction* UOneStoreFlowAsyncAction::LaunchSignInFlow()
{
	UOneStoreFlowAsyncAction* Node = NewObject<UOneStoreFlowAsyncAction>();
	Node->Start = [](FOneStoreCallback Done) { UOneStoreExtensions::LaunchSignInFlow(Done); };
	return Node;
}

UOneStoreFlowAsyncAction* UOneStoreFlowAsyncAction::LaunchUpdateOrInstallFlow()
{
	UOneStoreFlowAsyncAction* Node = NewObject<UOneStoreFlowAsyncAction>();
	Node->Start = [](FOneStoreCallback Done) { UOneStoreExtensions::LaunchUpdateOrInstallFlow(Done); };
	return Node;
}

UOneStoreFlowAsyncAction* UOneStoreFlowAsyncAction::ResolveStoreAction(int32 StoreCode)
{
	UOneStoreFlowAsyncAction* Node = NewObject<UOneStoreFlowAsyncAction>();
	Node->Start = [StoreCode](FOneStoreCallback Done) { UOneStoreExtensions::ResolveStoreAction(StoreCode, Done); };
	return Node;
}

void UOneStoreFlowAsyncAction::Activate()
{
	AddToRoot();
	Start(FOneStoreCallback::CreateWeakLambda(this, [this](const FOneStoreResult& Result)
	{
		(Result.IsOk() ? OnSuccess : OnFailure).Broadcast(Result);
		RemoveFromRoot();
		SetReadyToDestroy();
	}));
}

// ── License ───────────────────────────────────────────────

UOneStoreLicenseAsyncAction* UOneStoreLicenseAsyncAction::QueryLicense(const FString& PublicKey, bool bStrict)
{
	UOneStoreLicenseAsyncAction* Node = NewObject<UOneStoreLicenseAsyncAction>();
	Node->PublicKey = PublicKey;
	Node->bStrict = bStrict;
	return Node;
}

void UOneStoreLicenseAsyncAction::Activate()
{
	AddToRoot();
	FOneStoreLicenseCallback Done = FOneStoreLicenseCallback::CreateWeakLambda(this, [this](const FOneStoreLicenseResult& Result)
	{
		(Result.Status == EOneStoreLicenseStatus::Licensed ? OnLicensed : OnNotLicensed).Broadcast(Result);
		RemoveFromRoot();
		SetReadyToDestroy();
	});
	if (bStrict)
	{
		UOneStoreExtensions::StrictQueryLicense(PublicKey, Done);
	}
	else
	{
		UOneStoreExtensions::QueryLicense(PublicKey, Done);
	}
}

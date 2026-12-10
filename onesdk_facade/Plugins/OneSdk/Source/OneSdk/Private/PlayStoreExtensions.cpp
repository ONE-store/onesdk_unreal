// Copyright One store Co., Ltd.

#include "PlayStoreExtensions.h"
#include "OneSdkPurchase.h"
#include "OneSdkBridge.h"
#include "OneSdkPurchaseJson.h"

using namespace OneSdkPurchaseJson;

namespace
{
	// Java extension name: "<store>:<operation>". Java answers DeveloperError when the Google Play adapter is not active
	FString PlayOp(const TCHAR* Name)
	{
		return FString(TEXT("playstore:")) + Name;
	}

	TSharedRef<FJsonObject> PurchaseArgs(const FOneSdkPurchaseData& Purchase)
	{
		TSharedRef<FJsonObject> Args = MakeShared<FJsonObject>();
		if (Purchase.IsValid())
		{
			Args->SetObjectField(TEXT("purchase"), ToJson(Purchase));
		}
		return Args;
	}

	FString QueryId(const TCHAR* Name, const FOneSdkPurchaseData& Purchase)
	{
		if (!UPlayStoreExtensions::IsAvailable() || !Purchase.IsValid())
		{
			return FString();
		}
		return OneSdkBridge::InvokeSync(PlayOp(Name), PurchaseArgs(Purchase));
	}
}

bool UPlayStoreExtensions::IsAvailable()
{
#if ONESDK_WITH_GOOGLEPLAY
	return UOneSdkPurchase::GetActiveStore() == EOneSdkStore::GooglePlay;
#else
	return false;
#endif
}

FString UPlayStoreExtensions::AccountId(const FOneSdkPurchaseData& Purchase)
{
	return QueryId(TEXT("accountId"), Purchase);
}

FString UPlayStoreExtensions::ProfileId(const FOneSdkPurchaseData& Purchase)
{
	return QueryId(TEXT("profileId"), Purchase);
}

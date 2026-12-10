// Copyright One store Co., Ltd.

#include "OneSdkPurchase.h"
#include "OneSdkBridge.h"
#include "OneSdkPurchaseJson.h"
#include "OneSdkSettings.h"
#include "Dom/JsonValue.h"

using namespace OneSdkPurchaseJson;

void UOneSdkPurchase::Configure(const FOneSdkPurchaseConfig& Config)
{
	if (!OneSdkBridge::MarkConfigured())
	{
		UE_LOG(LogOneSdk, Warning, TEXT("[purchase] Configure after the first request (or a second Configure) is ignored"));
		return;
	}

	const UOneSdkSettings* Settings = GetDefault<UOneSdkSettings>();
	const FString OneStoreKey = Config.OneStorePublicKey.IsEmpty() ? Settings->OneStorePublicKey : Config.OneStorePublicKey;
	const FString& GooglePlayKey = Config.GooglePlayPublicKey;

	// ONEsdk takes one public key: the key of the store being built. Builds with ONE store (with both stores, ONEsdk core uses the
	// ONE store adapter registered first) pass the ONE store key; Google Play only builds pass the Play key.
	// The App Store has no public key (StoreKit verifies transactions), so the iOS bridge does not read it
	TSharedRef<FJsonObject> Args = MakeShared<FJsonObject>();
	Args->SetStringField(TEXT("publicKey"), ONESDK_WITH_ONESTORE ? OneStoreKey : GooglePlayKey);
	FString Included;
	if (ONESDK_WITH_ONESTORE) Included += TEXT("onestore,");
	if (ONESDK_WITH_GOOGLEPLAY) Included += TEXT("googleplay,");
	if (ONESDK_WITH_APPSTORE) Included += TEXT("appstore,");
	Args->SetStringField(TEXT("includedStores"), Included);
	Args->SetBoolField(TEXT("debugLog"), Settings->bDebugLog);

	OneSdkBridge::InvokeSync(TEXT("configure"), Args);
	UE_LOG(LogOneSdk, Log, TEXT("[purchase] configured (ONE store included=%d, Google Play included=%d, App Store included=%d)"),
		ONESDK_WITH_ONESTORE, ONESDK_WITH_GOOGLEPLAY, ONESDK_WITH_APPSTORE);
}

void UOneSdkPurchase::Disconnect()
{
	OneSdkBridge::Post(TEXT("disconnect"), MakeShared<FJsonObject>());
}

EOneSdkStore UOneSdkPurchase::GetActiveStore()
{
	OneSdkBridge::EnsureConfigured();
	return ParseStore(OneSdkBridge::InvokeSync(TEXT("activeStore"), MakeShared<FJsonObject>()));
}

bool UOneSdkPurchase::IsOneStoreIncluded()
{
	return ONESDK_WITH_ONESTORE != 0;
}

bool UOneSdkPurchase::IsGooglePlayIncluded()
{
	return ONESDK_WITH_GOOGLEPLAY != 0;
}

bool UOneSdkPurchase::IsAppStoreIncluded()
{
	return ONESDK_WITH_APPSTORE != 0;
}

FString UOneSdkPurchase::GetSdkVersion()
{
#if PLATFORM_IOS
	// The frameworks are bundled with the plugin, so the version comes from the binary itself
	return OneSdkBridge::InvokeSync(TEXT("sdkVersion"), MakeShared<FJsonObject>());
#else
	return GetDefault<UOneSdkSettings>()->OneSdkVersion;
#endif
}

void UOneSdkPurchase::SetDebugLog(bool bEnabled)
{
	TSharedRef<FJsonObject> Args = MakeShared<FJsonObject>();
	Args->SetBoolField(TEXT("enabled"), bEnabled);
	OneSdkBridge::InvokeSync(TEXT("setDebugLog"), Args);
}

FString UOneSdkPurchase::DescribePurchaseResult(const FOneSdkPurchaseResult& Result)
{
	if (Result.IsOk())
	{
		return FString::Printf(TEXT("%s OK"), *Result.Operation);
	}
	FString Text = FString::Printf(TEXT("%s %s (error=%s storeCode=%d %s) %s"),
		*Result.Operation, *PurchaseStatusName(Result.Status), *Result.ErrorCode, Result.StoreCode, *Result.StoreCodeName, *Result.Message);
	if (!Result.Hint.IsEmpty())
	{
		Text += TEXT("\n  hint: ") + Result.Hint;
	}
	return Text;
}

void UOneSdkPurchase::Connect(FOneSdkPurchaseCallback Callback)
{
	OneSdkBridge::Invoke(TEXT("connect"), MakeShared<FJsonObject>(), [Callback](const TSharedRef<FJsonObject>& Json)
	{
		Callback.ExecuteIfBound(ParsePurchaseResult(Json));
	});
}

void UOneSdkPurchase::QueryProductDetails(const TArray<FString>& ProductIds, EOneSdkProductType Type, FOneSdkProductDetailsCallback Callback)
{
	TSharedRef<FJsonObject> Args = MakeShared<FJsonObject>();
	TArray<TSharedPtr<FJsonValue>> Ids;
	for (const FString& Id : ProductIds)
	{
		Ids.Add(MakeShared<FJsonValueString>(Id));
	}
	Args->SetArrayField(TEXT("productIds"), Ids);
	Args->SetStringField(TEXT("productType"), ProductTypeName(Type));

	OneSdkBridge::Invoke(TEXT("queryProductDetails"), Args, [Callback](const TSharedRef<FJsonObject>& Json)
	{
		Callback.ExecuteIfBound(ParseProductDetailsResult(Json));
	});
}

void UOneSdkPurchase::Purchase(const FOneSdkPurchaseParams& Params, FOneSdkPurchaseCallback Callback)
{
	OneSdkBridge::Invoke(TEXT("purchase"), ToJson(Params), [Callback](const TSharedRef<FJsonObject>& Json)
	{
		Callback.ExecuteIfBound(ParsePurchaseResult(Json));
	});
}

void UOneSdkPurchase::Consume(const FOneSdkPurchaseData& Purchase, FOneSdkPurchaseCallback Callback)
{
	TSharedRef<FJsonObject> Args = MakeShared<FJsonObject>();
	Args->SetObjectField(TEXT("purchase"), ToJson(Purchase));
	OneSdkBridge::Invoke(TEXT("consume"), Args, [Callback](const TSharedRef<FJsonObject>& Json)
	{
		Callback.ExecuteIfBound(ParsePurchaseResult(Json));
	});
}

void UOneSdkPurchase::Acknowledge(const FOneSdkPurchaseData& Purchase, FOneSdkPurchaseCallback Callback)
{
	TSharedRef<FJsonObject> Args = MakeShared<FJsonObject>();
	Args->SetObjectField(TEXT("purchase"), ToJson(Purchase));
	OneSdkBridge::Invoke(TEXT("acknowledge"), Args, [Callback](const TSharedRef<FJsonObject>& Json)
	{
		Callback.ExecuteIfBound(ParsePurchaseResult(Json));
	});
}

void UOneSdkPurchase::LaunchManageSubscription(const FOneSdkPurchaseData& Purchase)
{
	TSharedRef<FJsonObject> Args = MakeShared<FJsonObject>();
	if (Purchase.IsValid())
	{
		Args->SetObjectField(TEXT("purchase"), ToJson(Purchase));
	}
	OneSdkBridge::Invoke(TEXT("launchManageSubscription"), Args, [](const TSharedRef<FJsonObject>& Json)
	{
		// Only opens the screen. The SDK logs failures
	});
}

void UOneSdkPurchase::QueryPurchases(EOneSdkProductType Type, FOneSdkPurchasesCallback Callback)
{
	TSharedRef<FJsonObject> Args = MakeShared<FJsonObject>();
	Args->SetStringField(TEXT("productType"), ProductTypeName(Type));
	OneSdkBridge::Invoke(TEXT("queryPurchases"), Args, [Callback](const TSharedRef<FJsonObject>& Json)
	{
		Callback.ExecuteIfBound(ParsePurchasesResult(Json));
	});
}

FOneSdkPurchasesUpdated& UOneSdkPurchase::OnPurchasesUpdated()
{
	static FOneSdkPurchasesUpdated Delegate;
	return Delegate;
}

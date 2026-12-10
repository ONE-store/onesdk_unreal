// Copyright One store Co., Ltd.

#include "OneStoreExtensions.h"
#include "OneSdkPurchase.h"
#include "OneSdkBridge.h"
#include "OneSdkPurchaseJson.h"
#include "OneSdkSettings.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

using namespace OneSdkPurchaseJson;

namespace
{
	// Java extension name: "<store>:<operation>". Java answers DeveloperError when the ONE store adapter is not active
	const TCHAR* const Prefix = TEXT("onestore:");

	FString OneStoreOp(const TCHAR* Name)
	{
		return FString(Prefix) + Name;
	}

	/** Finishes without calling Java when ONE store is not in the build, so apps can build every Flavor with the same code */
	bool IncludedOrFail(const TCHAR* Name, OneSdkBridge::FResultHandler& Handler)
	{
#if ONESDK_WITH_ONESTORE
		return true;
#else
		OneSdkBridge::CompleteLocally(Name, TEXT("DEVELOPER_ERROR"),
			TEXT("ONE store is not included in this build (OneSdk Flavor)"), MoveTemp(Handler));
		return false;
#endif
	}

	void InvokeExtension(const TCHAR* Name, const TSharedRef<FJsonObject>& Args, OneSdkBridge::FResultHandler Handler)
	{
		if (IncludedOrFail(Name, Handler))
		{
			OneSdkBridge::Invoke(OneStoreOp(Name), Args, MoveTemp(Handler));
		}
	}
}

bool UOneStoreExtensions::IsAvailable()
{
#if ONESDK_WITH_ONESTORE
	return UOneSdkPurchase::GetActiveStore() == EOneSdkStore::OneStore;
#else
	return false;
#endif
}

FString UOneStoreExtensions::DeveloperPayload(const FOneSdkPurchaseData& Purchase)
{
	// Not a neutral field - read it from the original JSON
	TSharedPtr<FJsonObject> Json;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Purchase.OriginalJson);
	FString Payload;
	if (FJsonSerializer::Deserialize(Reader, Json) && Json.IsValid())
	{
		Json->TryGetStringField(TEXT("developerPayload"), Payload);
	}
	return Payload;
}

EOneStoreStoreType UOneStoreExtensions::GetStoreType()
{
	OneSdkBridge::EnsureConfigured();
	// Use the ONE store extension when available (includes developer mode), otherwise the installer name
	const FString Type = OneSdkBridge::InvokeSync(TEXT("storeType"), MakeShared<FJsonObject>());
	if (Type == TEXT("ONESTORE")) return EOneStoreStoreType::OneStore;
	if (Type == TEXT("VENDING")) return EOneStoreStoreType::Vending;
	if (Type == TEXT("ETC")) return EOneStoreStoreType::Etc;
	return EOneStoreStoreType::Unknown;
}

void UOneStoreExtensions::ManageRecurringProduct(const FOneSdkPurchaseData& AutoPurchase, EOneStoreRecurringAction Action, FOneSdkPurchaseCallback Callback)
{
	TSharedRef<FJsonObject> Args = MakeShared<FJsonObject>();
	Args->SetObjectField(TEXT("purchase"), ToJson(AutoPurchase));
	Args->SetStringField(TEXT("action"), Action == EOneStoreRecurringAction::Reactivate ? TEXT("REACTIVATE") : TEXT("CANCEL"));
	InvokeExtension(TEXT("manageRecurringProduct"), Args, [Callback](const TSharedRef<FJsonObject>& Json)
	{
		Callback.ExecuteIfBound(ParsePurchaseResult(Json));
	});
}

void UOneStoreExtensions::FetchStoreCode(FOneStoreStoreCodeCallback Callback)
{
	InvokeExtension(TEXT("fetchStoreCode"), MakeShared<FJsonObject>(), [Callback](const TSharedRef<FJsonObject>& Json)
	{
		Callback.ExecuteIfBound(ParsePurchaseResult(Json), ExtraString(Json, TEXT("storeCode")));
	});
}

void UOneStoreExtensions::LaunchSignInFlow(FOneStoreCallback Callback)
{
	InvokeExtension(TEXT("launchSignInFlow"), MakeShared<FJsonObject>(), [Callback](const TSharedRef<FJsonObject>& Json)
	{
		Callback.ExecuteIfBound(ParseOneStoreResult(Json));
	});
}

void UOneStoreExtensions::LaunchUpdateOrInstallFlow(FOneStoreCallback Callback)
{
	InvokeExtension(TEXT("launchUpdateOrInstallFlow"), MakeShared<FJsonObject>(), [Callback](const TSharedRef<FJsonObject>& Json)
	{
		Callback.ExecuteIfBound(ParseOneStoreResult(Json));
	});
}

bool UOneStoreExtensions::CanResolveStoreAction(int32 StoreCode)
{
	return StoreCode == OneStoreStoreCode::NeedLogin
		|| StoreCode == OneStoreStoreCode::NeedUpdate
		|| StoreCode == OneStoreStoreCode::ClientNotEnabled;
}

void UOneStoreExtensions::ResolveStoreAction(int32 StoreCode, FOneStoreCallback Callback)
{
	if (StoreCode == OneStoreStoreCode::NeedLogin)
	{
		LaunchSignInFlow(MoveTemp(Callback));
	}
	else if (CanResolveStoreAction(StoreCode))
	{
		LaunchUpdateOrInstallFlow(MoveTemp(Callback));
	}
	else
	{
		OneSdkBridge::CompleteLocally(TEXT("resolveStoreAction"), TEXT("DEVELOPER_ERROR"),
			FString::Printf(TEXT("store code %d has no ONE store flow (10, 11 and 1010 do)"), StoreCode),
			[Callback](const TSharedRef<FJsonObject>& Json)
		{
			Callback.ExecuteIfBound(ParseOneStoreResult(Json));
		});
	}
}

static void CheckLicense(const TCHAR* Name, const FString& PublicKey, FOneStoreLicenseCallback Callback)
{
	TSharedRef<FJsonObject> Args = MakeShared<FJsonObject>();
	Args->SetStringField(TEXT("publicKey"), PublicKey.IsEmpty() ? GetDefault<UOneSdkSettings>()->OneStorePublicKey : PublicKey);
	InvokeExtension(Name, Args, [Callback](const TSharedRef<FJsonObject>& Json)
	{
		Callback.ExecuteIfBound(ParseLicenseResult(Json));
	});
}

void UOneStoreExtensions::QueryLicense(const FString& PublicKey, FOneStoreLicenseCallback Callback)
{
	CheckLicense(TEXT("queryLicense"), PublicKey, MoveTemp(Callback));
}

void UOneStoreExtensions::StrictQueryLicense(const FString& PublicKey, FOneStoreLicenseCallback Callback)
{
	CheckLicense(TEXT("strictQueryLicense"), PublicKey, MoveTemp(Callback));
}

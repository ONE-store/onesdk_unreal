// Copyright One store Co., Ltd.

#include "AppStoreExtensions.h"
#include "OneSdkPurchase.h"
#include "OneSdkBridge.h"
#include "OneSdkPurchaseJson.h"

namespace
{
	// Native extension name: "<store>:<operation>"
	FString AppStoreOp(const TCHAR* Name)
	{
		return FString(TEXT("appstore:")) + Name;
	}

	TSharedRef<FJsonObject> AppStorePurchaseArgs(const FOneSdkPurchaseData& Purchase)
	{
		TSharedRef<FJsonObject> Args = MakeShared<FJsonObject>();
		if (Purchase.IsValid())
		{
			Args->SetObjectField(TEXT("purchase"), OneSdkPurchaseJson::ToJson(Purchase));
		}
		return Args;
	}

	/** Finishes without calling the native side when the App Store is not in the build, so apps can build every platform with the same code */
	void InvokeAppStoreExtension(const TCHAR* Name, const TSharedRef<FJsonObject>& Args, FOneSdkPurchaseCallback Callback)
	{
		OneSdkBridge::FResultHandler Handler = [Callback](const TSharedRef<FJsonObject>& Json)
		{
			Callback.ExecuteIfBound(OneSdkPurchaseJson::ParsePurchaseResult(Json));
		};
#if ONESDK_WITH_APPSTORE
		OneSdkBridge::Invoke(AppStoreOp(Name), Args, MoveTemp(Handler));
#else
		OneSdkBridge::CompleteLocally(Name, TEXT("DEVELOPER_ERROR"), TEXT("The App Store is not included in this build (iOS only)"), MoveTemp(Handler));
#endif
	}

	FString ReadAppStoreValue(const TCHAR* Name, const FOneSdkPurchaseData& Purchase)
	{
		if (!UAppStoreExtensions::IsAvailable() || !Purchase.IsValid())
		{
			return FString();
		}
		return OneSdkBridge::InvokeSync(AppStoreOp(Name), AppStorePurchaseArgs(Purchase));
	}

	/** Yes / no values of the device or a product - false when the App Store is not the store */
	bool ReadAppStoreFlag(const TCHAR* Name, const TSharedRef<FJsonObject>& Args)
	{
		return UAppStoreExtensions::IsAvailable() && OneSdkBridge::InvokeSync(AppStoreOp(Name), Args) == TEXT("true");
	}
}

bool UAppStoreExtensions::IsAvailable()
{
#if ONESDK_WITH_APPSTORE
	return UOneSdkPurchase::GetActiveStore() == EOneSdkStore::AppStore;
#else
	return false;
#endif
}

FString UAppStoreExtensions::AppAccountToken(const FOneSdkPurchaseData& Purchase)
{
	return ReadAppStoreValue(TEXT("appAccountToken"), Purchase);
}

int64 UAppStoreExtensions::ExpirationTime(const FOneSdkPurchaseData& Purchase)
{
	const FString Time = ReadAppStoreValue(TEXT("expirationTime"), Purchase);
	return Time.IsEmpty() ? 0 : FCString::Atoi64(*Time);
}

bool UAppStoreExtensions::CanMakePayments()
{
	return ReadAppStoreFlag(TEXT("canMakePayments"), MakeShared<FJsonObject>());
}

bool UAppStoreExtensions::IsFamilyShareable(const FOneSdkProductDetails& Product)
{
	TSharedRef<FJsonObject> Args = MakeShared<FJsonObject>();
	Args->SetStringField(TEXT("productId"), Product.ProductId);
	return ReadAppStoreFlag(TEXT("isFamilyShareable"), Args);
}

bool UAppStoreExtensions::IsPromotedPurchaseSupported()
{
	return ReadAppStoreFlag(TEXT("isPromotedPurchaseSupported"), MakeShared<FJsonObject>());
}

void UAppStoreExtensions::RestorePurchases(FOneSdkPurchaseCallback Callback)
{
	InvokeAppStoreExtension(TEXT("restorePurchases"), MakeShared<FJsonObject>(), MoveTemp(Callback));
}

void UAppStoreExtensions::BeginRefundRequest(const FOneSdkPurchaseData& Purchase, FOneSdkPurchaseCallback Callback)
{
	InvokeAppStoreExtension(TEXT("beginRefundRequest"), AppStorePurchaseArgs(Purchase), MoveTemp(Callback));
}

void UAppStoreExtensions::QueryStorefront(FAppStoreStorefrontCallback Callback)
{
	OneSdkBridge::FResultHandler Handler = [Callback](const TSharedRef<FJsonObject>& Json)
	{
		// Not known (or not an iOS build) = both values empty
		FAppStoreStorefront Storefront;
		Storefront.CountryCode = OneSdkPurchaseJson::ExtraString(Json, TEXT("countryCode"));
		Storefront.StorefrontId = OneSdkPurchaseJson::ExtraString(Json, TEXT("storefrontId"));
		Callback.ExecuteIfBound(Storefront);
	};
#if ONESDK_WITH_APPSTORE
	OneSdkBridge::Invoke(AppStoreOp(TEXT("storefront")), MakeShared<FJsonObject>(), MoveTemp(Handler));
#else
	OneSdkBridge::CompleteLocally(TEXT("storefront"), TEXT("DEVELOPER_ERROR"), TEXT("The App Store is not included in this build (iOS only)"), MoveTemp(Handler));
#endif
}

void UAppStoreExtensions::PresentOfferCodeRedeemSheet(FOneSdkPurchaseCallback Callback)
{
	InvokeAppStoreExtension(TEXT("presentOfferCodeRedeemSheet"), MakeShared<FJsonObject>(), MoveTemp(Callback));
}

void UAppStoreExtensions::SetPromotedPurchaseHandler(FAppStorePromotedPurchaseHandler Handler)
{
#if ONESDK_WITH_APPSTORE
	const bool bEnabled = Handler.IsBound();
	if (bEnabled)
	{
		OneSdkBridge::SetPromotedPurchaseHandler([Handler](const TSharedRef<FJsonObject>& Product)
		{
			Handler.ExecuteIfBound(OneSdkPurchaseJson::ParseProductDetails(Product));
		});
	}
	else
	{
		OneSdkBridge::SetPromotedPurchaseHandler(nullptr);
	}

	// ONEsdk watches promoted purchases from the purchase configure on, and hands over the products kept so far when the listener is set
	OneSdkBridge::EnsureConfigured();
	TSharedRef<FJsonObject> Args = MakeShared<FJsonObject>();
	Args->SetBoolField(TEXT("enabled"), bEnabled);
	OneSdkBridge::InvokeSync(AppStoreOp(TEXT("setPromotedPurchaseListener")), Args);
#endif
}

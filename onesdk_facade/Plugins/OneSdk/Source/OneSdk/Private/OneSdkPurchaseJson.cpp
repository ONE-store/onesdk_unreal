// Copyright One store Co., Ltd.

#include "OneSdkPurchaseJson.h"
#include "Dom/JsonValue.h"

namespace OneSdkPurchaseJson
{
	// Same order as the Java Status names - EOneSdkPurchaseStatus
	static const TCHAR* const PurchaseStatusNames[] = {
		TEXT("OK"),
		TEXT("USER_CANCELED"),
		TEXT("ITEM_ALREADY_OWNED"),
		TEXT("ITEM_NOT_OWNED"),
		TEXT("ITEM_UNAVAILABLE"),
		TEXT("PURCHASE_IN_PROGRESS"),
		TEXT("PURCHASE_NOT_ALLOWED"),
		TEXT("FEATURE_NOT_SUPPORTED"),
		TEXT("PAYMENT_FAILED"),
		TEXT("STORE_ACTION_REQUIRED"),
		TEXT("SERVICE_UNAVAILABLE"),
		TEXT("SIGNATURE_INVALID"),
		TEXT("DEVELOPER_ERROR"),
		TEXT("ERROR"),
		TEXT("MODULE_NOT_INSTALLED"),
		TEXT("NOT_INITIALIZED"),
	};
	static_assert(UE_ARRAY_COUNT(PurchaseStatusNames) == static_cast<int32>(EOneSdkPurchaseStatus::NotInitialized) + 1,
		"PurchaseStatusNames must match EOneSdkPurchaseStatus");

	FString ProductTypeName(EOneSdkProductType Type)
	{
		switch (Type)
		{
		case EOneSdkProductType::Subs: return TEXT("SUBS");
		case EOneSdkProductType::Auto: return TEXT("AUTO");
		default: return TEXT("INAPP");
		}
	}

	EOneSdkProductType ParseProductType(const FString& Name)
	{
		if (Name == TEXT("SUBS")) return EOneSdkProductType::Subs;
		if (Name == TEXT("AUTO")) return EOneSdkProductType::Auto;
		return EOneSdkProductType::InApp;
	}

	FString ReplacementModeName(EOneSdkReplacementMode Mode)
	{
		switch (Mode)
		{
		case EOneSdkReplacementMode::ChargeProratedPrice: return TEXT("CHARGE_PRORATED_PRICE");
		case EOneSdkReplacementMode::WithoutProration: return TEXT("WITHOUT_PRORATION");
		case EOneSdkReplacementMode::Deferred: return TEXT("DEFERRED");
		case EOneSdkReplacementMode::ChargeFullPrice: return TEXT("CHARGE_FULL_PRICE");
		default: return TEXT("WITH_TIME_PRORATION");
		}
	}

	EOneSdkPurchaseStatus ParsePurchaseStatus(const FString& Name)
	{
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(PurchaseStatusNames); ++Index)
		{
			if (Name == PurchaseStatusNames[Index])
			{
				return static_cast<EOneSdkPurchaseStatus>(Index);
			}
		}
		return EOneSdkPurchaseStatus::Error;
	}

	FString PurchaseStatusName(EOneSdkPurchaseStatus Status)
	{
		return PurchaseStatusNames[static_cast<int32>(Status)];
	}

	EOneSdkStore ParseStore(const FString& StoreId)
	{
		if (StoreId == TEXT("onestore")) return EOneSdkStore::OneStore;
		if (StoreId == TEXT("googleplay")) return EOneSdkStore::GooglePlay;
		if (StoreId == TEXT("appstore")) return EOneSdkStore::AppStore;
		return EOneSdkStore::None;
	}

	static EOneSdkPurchaseState ParsePurchaseState(const FString& Name)
	{
		if (Name == TEXT("PENDING")) return EOneSdkPurchaseState::Pending;
		if (Name == TEXT("CANCELED")) return EOneSdkPurchaseState::Canceled;
		if (Name == TEXT("REFUNDED")) return EOneSdkPurchaseState::Refunded;
		return EOneSdkPurchaseState::Purchased;
	}

	static FString PurchaseStateName(EOneSdkPurchaseState State)
	{
		switch (State)
		{
		case EOneSdkPurchaseState::Pending: return TEXT("PENDING");
		case EOneSdkPurchaseState::Canceled: return TEXT("CANCELED");
		case EOneSdkPurchaseState::Refunded: return TEXT("REFUNDED");
		default: return TEXT("PURCHASED");
		}
	}

	static FString GetString(const TSharedPtr<FJsonObject>& Json, const TCHAR* Key)
	{
		FString Value;
		if (Json.IsValid())
		{
			Json->TryGetStringField(Key, Value);
		}
		return Value;
	}

	static int64 GetInt64(const TSharedPtr<FJsonObject>& Json, const TCHAR* Key)
	{
		int64 Value = 0;
		if (Json.IsValid())
		{
			Json->TryGetNumberField(Key, Value);
		}
		return Value;
	}

	static bool GetBool(const TSharedPtr<FJsonObject>& Json, const TCHAR* Key)
	{
		bool Value = false;
		if (Json.IsValid())
		{
			Json->TryGetBoolField(Key, Value);
		}
		return Value;
	}

	TSharedRef<FJsonObject> ToJson(const FOneSdkPurchaseData& Purchase)
	{
		TSharedRef<FJsonObject> Json = MakeShared<FJsonObject>();
		Json->SetStringField(TEXT("productId"), Purchase.ProductId);
		Json->SetStringField(TEXT("productType"), ProductTypeName(Purchase.ProductType));
		Json->SetStringField(TEXT("purchaseToken"), Purchase.PurchaseToken);
		Json->SetStringField(TEXT("orderId"), Purchase.OrderId);
		Json->SetStringField(TEXT("state"), PurchaseStateName(Purchase.State));
		Json->SetBoolField(TEXT("isConfirmed"), Purchase.bIsConfirmed);
		Json->SetBoolField(TEXT("isAutoRenewing"), Purchase.bIsAutoRenewing);
		Json->SetNumberField(TEXT("purchaseTime"), static_cast<double>(Purchase.PurchaseTime));
		Json->SetNumberField(TEXT("quantity"), Purchase.Quantity);
		Json->SetStringField(TEXT("originalJson"), Purchase.OriginalJson);
		Json->SetStringField(TEXT("signature"), Purchase.Signature);
		return Json;
	}

	TSharedRef<FJsonObject> ToJson(const FOneSdkPurchaseParams& Params)
	{
		TSharedRef<FJsonObject> Json = MakeShared<FJsonObject>();
		Json->SetStringField(TEXT("productId"), Params.Product.ProductId);
		Json->SetStringField(TEXT("productType"), ProductTypeName(Params.Product.Type));
		Json->SetNumberField(TEXT("quantity"), Params.Quantity);

		if (Params.bSubscriptionUpdate)
		{
			TSharedRef<FJsonObject> Update = MakeShared<FJsonObject>();
			Update->SetObjectField(TEXT("oldPurchase"), ToJson(Params.OldPurchase));
			Update->SetStringField(TEXT("replacementMode"), ReplacementModeName(Params.ReplacementMode));
			Json->SetObjectField(TEXT("subscriptionUpdate"), Update);
		}

		TSharedRef<FJsonObject> OneStore = MakeShared<FJsonObject>();
		OneStore->SetStringField(TEXT("developerPayload"), Params.OneStoreOptions.DeveloperPayload);
		OneStore->SetStringField(TEXT("productName"), Params.OneStoreOptions.ProductName);
		OneStore->SetBoolField(TEXT("applyPromotion"), Params.OneStoreOptions.bApplyPromotion);
		OneStore->SetStringField(TEXT("gameUserId"), Params.OneStoreOptions.bApplyPromotion ? Params.OneStoreOptions.PromotionGameUserId : FString());
		Json->SetObjectField(TEXT("oneStore"), OneStore);

		TSharedRef<FJsonObject> GooglePlay = MakeShared<FJsonObject>();
		GooglePlay->SetStringField(TEXT("obfuscatedAccountId"), Params.GooglePlayOptions.ObfuscatedAccountId);
		GooglePlay->SetStringField(TEXT("obfuscatedProfileId"), Params.GooglePlayOptions.ObfuscatedProfileId);
		GooglePlay->SetStringField(TEXT("basePlanId"), Params.GooglePlayOptions.BasePlanId);
		GooglePlay->SetStringField(TEXT("purchaseOptionId"), Params.GooglePlayOptions.PurchaseOptionId);
		GooglePlay->SetStringField(TEXT("offerId"), Params.GooglePlayOptions.OfferId);
		GooglePlay->SetBoolField(TEXT("offerPersonalized"), Params.GooglePlayOptions.bOfferPersonalized);
		Json->SetObjectField(TEXT("googlePlay"), GooglePlay);

		TSharedRef<FJsonObject> AppStore = MakeShared<FJsonObject>();
		AppStore->SetStringField(TEXT("appAccountToken"), Params.AppStoreOptions.AppAccountToken);
		AppStore->SetBoolField(TEXT("simulatesAskToBuyInSandbox"), Params.AppStoreOptions.bSimulatesAskToBuyInSandbox);
		Json->SetObjectField(TEXT("appStore"), AppStore);

		return Json;
	}

	FOneSdkProductDetails ParseProductDetails(const TSharedPtr<FJsonObject>& Json)
	{
		FOneSdkProductDetails Details;
		Details.ProductId = GetString(Json, TEXT("productId"));
		Details.Type = ParseProductType(GetString(Json, TEXT("type")));
		Details.Title = GetString(Json, TEXT("title"));
		Details.Description = GetString(Json, TEXT("description"));
		Details.FormattedPrice = GetString(Json, TEXT("formattedPrice"));
		Details.PriceMicros = GetInt64(Json, TEXT("priceMicros"));
		Details.CurrencyCode = GetString(Json, TEXT("currencyCode"));
		Details.OriginalJson = GetString(Json, TEXT("originalJson"));

		const TSharedPtr<FJsonObject>* Subscription = nullptr;
		if (Json.IsValid() && Json->TryGetObjectField(TEXT("subscription"), Subscription) && Subscription)
		{
			Details.bHasSubscription = true;
			Details.Subscription.BillingPeriod = GetString(*Subscription, TEXT("billingPeriod"));
			Details.Subscription.FreeTrialPeriod = GetString(*Subscription, TEXT("freeTrialPeriod"));
			Details.Subscription.IntroductoryPrice = GetString(*Subscription, TEXT("introductoryPrice"));
			Details.Subscription.IntroductoryPriceMicros = GetInt64(*Subscription, TEXT("introductoryPriceMicros"));
			Details.Subscription.IntroductoryPricePeriod = GetString(*Subscription, TEXT("introductoryPricePeriod"));
			Details.Subscription.GracePeriod = GetString(*Subscription, TEXT("gracePeriod"));
		}
		return Details;
	}

	FOneSdkPurchaseData ParsePurchaseData(const TSharedPtr<FJsonObject>& Json)
	{
		FOneSdkPurchaseData Purchase;
		Purchase.ProductId = GetString(Json, TEXT("productId"));
		Purchase.ProductType = ParseProductType(GetString(Json, TEXT("productType")));
		Purchase.PurchaseToken = GetString(Json, TEXT("purchaseToken"));
		Purchase.OrderId = GetString(Json, TEXT("orderId"));
		Purchase.State = ParsePurchaseState(GetString(Json, TEXT("state")));
		Purchase.bIsConfirmed = GetBool(Json, TEXT("isConfirmed"));
		Purchase.bIsAutoRenewing = GetBool(Json, TEXT("isAutoRenewing"));
		Purchase.PurchaseTime = GetInt64(Json, TEXT("purchaseTime"));
		Purchase.Quantity = FMath::Max(1, static_cast<int32>(GetInt64(Json, TEXT("quantity"))));
		Purchase.OriginalJson = GetString(Json, TEXT("originalJson"));
		Purchase.Signature = GetString(Json, TEXT("signature"));
		return Purchase;
	}

	/** All three results share the same diagnostic fields */
	template <typename TResult>
	static void ReadDiagnostics(const TSharedRef<FJsonObject>& Json, TResult& Result)
	{
		Result.Status = ParsePurchaseStatus(GetString(Json, TEXT("status")));
		Result.Store = GetString(Json, TEXT("store"));
		Result.Operation = GetString(Json, TEXT("operation"));
		Result.StoreCode = static_cast<int32>(GetInt64(Json, TEXT("storeCode")));
		Result.StoreCodeName = GetString(Json, TEXT("storeCodeName"));
		Result.Message = GetString(Json, TEXT("message"));
		Result.ErrorCode = GetString(Json, TEXT("errorCode"));
		Result.Hint = GetString(Json, TEXT("hint"));
	}

	FOneSdkPurchaseResult ParsePurchaseResult(const TSharedRef<FJsonObject>& Json)
	{
		FOneSdkPurchaseResult Result;
		ReadDiagnostics(Json, Result);
		const TSharedPtr<FJsonObject>* Purchase = nullptr;
		if (Json->TryGetObjectField(TEXT("purchase"), Purchase) && Purchase)
		{
			Result.Purchase = ParsePurchaseData(*Purchase);
		}
		return Result;
	}

	FOneSdkProductDetailsResult ParseProductDetailsResult(const TSharedRef<FJsonObject>& Json)
	{
		FOneSdkProductDetailsResult Result;
		ReadDiagnostics(Json, Result);
		const TArray<TSharedPtr<FJsonValue>>* Items = nullptr;
		if (Json->TryGetArrayField(TEXT("productDetails"), Items) && Items)
		{
			for (const TSharedPtr<FJsonValue>& Item : *Items)
			{
				if (Item.IsValid() && Item->Type == EJson::Object)
				{
					Result.ProductDetails.Add(ParseProductDetails(Item->AsObject()));
				}
			}
		}
		return Result;
	}

	FOneSdkPurchasesResult ParsePurchasesResult(const TSharedRef<FJsonObject>& Json)
	{
		FOneSdkPurchasesResult Result;
		ReadDiagnostics(Json, Result);
		const TArray<TSharedPtr<FJsonValue>>* Items = nullptr;
		if (Json->TryGetArrayField(TEXT("purchases"), Items) && Items)
		{
			for (const TSharedPtr<FJsonValue>& Item : *Items)
			{
				if (Item.IsValid() && Item->Type == EJson::Object)
				{
					Result.Purchases.Add(ParsePurchaseData(Item->AsObject()));
				}
			}
		}
		return Result;
	}

	FOneStoreResult ParseOneStoreResult(const TSharedRef<FJsonObject>& Json)
	{
		FOneStoreResult Result;
		const FString Status = GetString(Json, TEXT("status"));
		if (Status == TEXT("OK")) Result.Status = EOneStoreStatus::Ok;
		else if (Status == TEXT("USER_CANCELED")) Result.Status = EOneStoreStatus::UserCanceled;
		else if (Status == TEXT("STORE_ACTION_REQUIRED")) Result.Status = EOneStoreStatus::StoreActionRequired;
		else if (Status == TEXT("SERVICE_UNAVAILABLE")) Result.Status = EOneStoreStatus::ServiceUnavailable;
		else if (Status == TEXT("DEVELOPER_ERROR")) Result.Status = EOneStoreStatus::DeveloperError;
		else Result.Status = EOneStoreStatus::Error;

		Result.Operation = GetString(Json, TEXT("operation"));
		Result.StoreCode = static_cast<int32>(GetInt64(Json, TEXT("storeCode")));
		Result.StoreCodeName = GetString(Json, TEXT("storeCodeName"));
		Result.Message = GetString(Json, TEXT("message"));
		Result.ErrorCode = GetString(Json, TEXT("errorCode"));
		return Result;
	}

	FOneStoreLicenseResult ParseLicenseResult(const TSharedRef<FJsonObject>& Json)
	{
		FOneStoreLicenseResult Result;
		const FString Status = GetString(Json, TEXT("status"));
		if (Status == TEXT("LICENSED")) Result.Status = EOneStoreLicenseStatus::Licensed;
		else if (Status == TEXT("NOT_LICENSED")) Result.Status = EOneStoreLicenseStatus::NotLicensed;
		else if (Status == TEXT("USER_CANCELED")) Result.Status = EOneStoreLicenseStatus::UserCanceled;
		else if (Status == TEXT("STORE_ACTION_REQUIRED")) Result.Status = EOneStoreLicenseStatus::StoreActionRequired;
		else if (Status == TEXT("SERVICE_UNAVAILABLE")) Result.Status = EOneStoreLicenseStatus::ServiceUnavailable;
		else if (Status == TEXT("DEVELOPER_ERROR")) Result.Status = EOneStoreLicenseStatus::DeveloperError;
		else Result.Status = EOneStoreLicenseStatus::Error;

		Result.License = ExtraString(Json, TEXT("license"));
		Result.Signature = ExtraString(Json, TEXT("signature"));
		Result.Operation = GetString(Json, TEXT("operation"));
		Result.StoreCode = static_cast<int32>(GetInt64(Json, TEXT("storeCode")));
		Result.StoreCodeName = GetString(Json, TEXT("storeCodeName"));
		Result.Message = GetString(Json, TEXT("message"));
		Result.ErrorCode = GetString(Json, TEXT("errorCode"));
		return Result;
	}

	FString ExtraString(const TSharedRef<FJsonObject>& Json, const FString& Key)
	{
		const TSharedPtr<FJsonObject>* Extra = nullptr;
		FString Value;
		if (Json->TryGetObjectField(TEXT("extra"), Extra) && Extra && Extra->IsValid())
		{
			(*Extra)->TryGetStringField(Key, Value);
		}
		return Value;
	}
}

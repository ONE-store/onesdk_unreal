// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "OneSdkPurchaseTypes.h"
#include "OneStoreExtensions.h"

/**
 * JSON exchanged with Java <-> Unreal types. Statuses and types are exchanged as name strings (same names as the Java Status).
 */
namespace OneSdkPurchaseJson
{
	FString ProductTypeName(EOneSdkProductType Type);
	EOneSdkProductType ParseProductType(const FString& Name);
	FString ReplacementModeName(EOneSdkReplacementMode Mode);
	EOneSdkPurchaseStatus ParsePurchaseStatus(const FString& Name);
	FString PurchaseStatusName(EOneSdkPurchaseStatus Status);
	EOneSdkStore ParseStore(const FString& StoreId);

	TSharedRef<FJsonObject> ToJson(const FOneSdkPurchaseData& Purchase);
	TSharedRef<FJsonObject> ToJson(const FOneSdkPurchaseParams& Params);

	FOneSdkProductDetails ParseProductDetails(const TSharedPtr<FJsonObject>& Json);
	FOneSdkPurchaseData ParsePurchaseData(const TSharedPtr<FJsonObject>& Json);

	FOneSdkPurchaseResult ParsePurchaseResult(const TSharedRef<FJsonObject>& Json);
	FOneSdkProductDetailsResult ParseProductDetailsResult(const TSharedRef<FJsonObject>& Json);
	FOneSdkPurchasesResult ParsePurchasesResult(const TSharedRef<FJsonObject>& Json);
	FOneStoreResult ParseOneStoreResult(const TSharedRef<FJsonObject>& Json);
	FOneStoreLicenseResult ParseLicenseResult(const TSharedRef<FJsonObject>& Json);

	/** String values of the extra object */
	FString ExtraString(const TSharedRef<FJsonObject>& Json, const FString& Key);
}

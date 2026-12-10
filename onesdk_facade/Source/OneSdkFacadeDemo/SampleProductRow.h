// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "OneSdkPurchaseTypes.h"
#include "SampleProductRow.generated.h"

/**
 * One row of the sample product table (Content/IAP/DT_Products) - an example of a game keeping its product list in a DataTable.
 * The row name is the game's name for the product (usually the same as the product ID). Game data such as rewards and display info can be added by extending this struct.
 */
USTRUCT(BlueprintType)
struct FSampleProductRow : public FTableRowBase
{
	GENERATED_BODY()

	/** Product ID registered in ONE store, Play Console and App Store Connect - enough when it is the same in every store */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "IAP")
	FString ProductId;

	/** Only when the ONE store product ID differs. Empty = ProductId */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "IAP")
	FString OneStoreProductId;

	/** Only when the Google Play product ID differs. Empty = ProductId */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "IAP")
	FString GooglePlayProductId;

	/** Only when the App Store product ID differs. Empty = ProductId */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "IAP")
	FString AppStoreProductId;

	/** Store product type - products and purchases are queried per type */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "IAP")
	EOneSdkProductType Type = EOneSdkProductType::InApp;

	/** Consume after the grant (can be bought again). Off = Acknowledge (bought once). Subscriptions are always acknowledged */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "IAP", meta = (EditCondition = "Type == EOneSdkProductType::InApp"))
	bool bConsumable = true;

	/**
	 * Gold granted for one purchase - multiplied by the quantity. 0 = no gold, only the owned or subscribed state changes.
	 * The reward is not derived from the store price: the same reward must be given when the product query fails or the currency differs.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "IAP|Reward", meta = (ClampMin = "0"))
	int32 GoldReward = 0;

	/** Play Console base plan ID - needed for a subscription with two or more base plans. Empty = not sent */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "IAP|Google Play")
	FString GooglePlayBasePlanId;

	/** Play Console offer ID - empty = the default offer */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "IAP|Google Play")
	FString GooglePlayOfferId;

	/** Play Console purchase option ID - one-time products only. Empty = not sent */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "IAP|Google Play")
	FString GooglePlayPurchaseOptionId;

	/** The product ID to use in that store */
	const FString& GetProductId(EOneSdkStore Store) const
	{
		const FString& Override = Store == EOneSdkStore::OneStore ? OneStoreProductId
			: Store == EOneSdkStore::GooglePlay ? GooglePlayProductId
			: Store == EOneSdkStore::AppStore ? AppStoreProductId : ProductId;
		return Override.IsEmpty() ? ProductId : Override;
	}
};

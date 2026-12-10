// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "OssProductRow.generated.h"

class UTexture2D;

/** Store product type. Offers are shown and finalized per type */
UENUM(BlueprintType)
enum class EOssProductType : uint8
{
	/** Managed product (INAPP). FinalizePurchase consumes it, so it can be bought again */
	InApp			UMETA(DisplayName = "INAPP"),
	/** Subscription (SUBS). FinalizePurchase acknowledges it */
	Subscription	UMETA(DisplayName = "SUBS"),
};

/**
 * One row of the sample product table (Content/IAP/DT_Products) - an example of a game keeping its product list in a DataTable.
 * The row name is the game's own name for the product (usually the product ID). The store answers with the title and the price;
 * what the game gives for a purchase (GoldReward) and how it shows the product (Icon) are game data, so they sit in the same row.
 *
 * There is no consumable flag: IOnlinePurchase::FinalizePurchase has no such parameter, so the online subsystem decides from the
 * product type (ONE store: INAPP consume, SUBS acknowledge).
 */
USTRUCT(BlueprintType)
struct FOssProductRow : public FTableRowBase
{
	GENERATED_BODY()

	/** Product ID registered in the ONE store Developer Center / Play Console. Fill in only this when both stores use the same ID */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "IAP")
	FString ProductId;

	/** ONE store product ID, only when it differs. Empty = ProductId */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "IAP")
	FString ONEstoreProductId;

	/** Google Play product ID, only when it differs. Empty = ProductId */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "IAP")
	FString GooglePlayProductId;

	/** Store product type */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "IAP")
	EOssProductType Type = EOssProductType::InApp;

	/** Gold given for one purchase. Never derive a reward from the store price: prices differ per currency and can change in the console */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Game", meta = (ClampMin = "0"))
	int32 GoldReward = 0;

	/** Picture on the product cell. Empty = the cell keeps its own picture */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Game")
	TSoftObjectPtr<UTexture2D> Icon;

	/** Product ID for the online subsystem in use (ONESTORE, GOOGLEPLAY, anything else = ProductId) */
	const FString& GetProductId(FName SubsystemName) const
	{
		static const FName ONEstore(TEXT("ONESTORE"));
		static const FName GooglePlay(TEXT("GOOGLEPLAY"));
		const FString& Override = SubsystemName == ONEstore ? ONEstoreProductId
			: SubsystemName == GooglePlay ? GooglePlayProductId : ProductId;
		return Override.IsEmpty() ? ProductId : Override;
	}
};

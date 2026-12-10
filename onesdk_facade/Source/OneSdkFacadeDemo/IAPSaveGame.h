// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "IAPSaveGame.generated.h"

/**
 * Local save data of the IAP sample.
 * The gold and the grant records are kept when the app is closed and started again.
 */
UCLASS()
class UIAPSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	/** Total gold - grows by GoldReward of the product table (DT_Products) */
	UPROPERTY()
	int64 GoldAmount = 0;

	/**
	 * Purchase tokens already granted. A grant comes before the confirmation (Consume or Acknowledge), so when the confirmation
	 * fails and the same purchase comes again, this list prevents a second grant. A consumable is removed after Consume (it does not come again).
	 */
	UPROPERTY()
	TArray<FString> GrantedTokens;
};

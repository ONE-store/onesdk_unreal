// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "IAPSaveGame.generated.h"

/** Sample-only persistence: a soft-currency counter that grows by the price of each finalized purchase. */
UCLASS()
class ONESTOREIAPOSSDEMO_API UIAPSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	static const TCHAR* SlotName() { return TEXT("ONEstoreOssSample"); }

	UPROPERTY(BlueprintReadWrite, Category = "ONE store Sample")
	int64 GoldAmount = 0;

	/** Purchase tokens already granted on this device, so a re-query does not grant twice. Real games record this on their server. */
	UPROPERTY(BlueprintReadWrite, Category = "ONE store Sample")
	TSet<FString> GrantedTokens;
};

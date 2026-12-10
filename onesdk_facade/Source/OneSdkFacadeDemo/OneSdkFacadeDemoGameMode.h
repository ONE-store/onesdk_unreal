// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "OneSdkFacadeDemoGameMode.generated.h"

/**
 * Sample game mode - the app has only screens (UI), so there is a player controller but no pawn or HUD.
 * The map is the engine's empty map (/Engine/Maps/Entry).
 */
UCLASS()
class AOneSdkFacadeDemoGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AOneSdkFacadeDemoGameMode();
};

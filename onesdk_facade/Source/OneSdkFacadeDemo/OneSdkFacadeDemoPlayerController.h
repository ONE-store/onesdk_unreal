// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "OneSdkFacadeDemoPlayerController.generated.h"

class UHomeScreenWidget;

/**
 * Sample player controller - starts the purchase subsystem and shows the home screen.
 * When the Android back key does not reach a screen (widget) because the focus is outside it, this class receives it and passes it to the top screen.
 */
UCLASS()
class AOneSdkFacadeDemoPlayerController : public APlayerController
{
	GENERATED_BODY()

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

private:
	void OnBackPressed();

	UPROPERTY()
	TObjectPtr<UHomeScreenWidget> HomeScreen;
};

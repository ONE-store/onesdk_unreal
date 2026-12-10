// Copyright One store Co., Ltd.

#include "OneSdkFacadeDemoGameMode.h"
#include "OneSdkFacadeDemoPlayerController.h"

AOneSdkFacadeDemoGameMode::AOneSdkFacadeDemoGameMode()
{
	PlayerControllerClass = AOneSdkFacadeDemoPlayerController::StaticClass();
	DefaultPawnClass = nullptr;
	HUDClass = nullptr;
}

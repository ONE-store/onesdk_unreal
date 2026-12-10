// Copyright One store Co., Ltd.

#include "SampleGameMode.h"
#include "SamplePlayerController.h"

ASampleGameMode::ASampleGameMode()
{
	DefaultPawnClass = nullptr;
	PlayerControllerClass = ASamplePlayerController::StaticClass();
}

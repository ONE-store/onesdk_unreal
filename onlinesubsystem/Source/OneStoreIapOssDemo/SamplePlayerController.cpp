// Copyright One store Co., Ltd.

#include "SamplePlayerController.h"
#include "Blueprint/UserWidget.h"
#include "GameFramework/GameModeBase.h"
#include "OssStoreTestScreen.h"
#include "OneStoreIapOssDemo.h"

ASamplePlayerController::ASamplePlayerController()
{
	bShowMouseCursor = true;
	DefaultMouseCursor = EMouseCursor::Default;
	// The store test screen builds its widget tree in code; a Blueprint controller may pick another widget.
	StoreWidgetClass = UOssStoreTestScreen::StaticClass();
}

void ASamplePlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (!IsLocalController())
	{
		return;
	}

	if (StoreWidgetClass)
	{
		StoreWidget = CreateWidget<UUserWidget>(this, StoreWidgetClass);
		if (StoreWidget)
		{
			StoreWidget->AddToViewport();
			UE_LOG(LogONEstoreSample, Log, TEXT("SamplePlayerController: showing store widget %s (game mode %s)"),
				*StoreWidgetClass->GetName(), GetWorld() && GetWorld()->GetAuthGameMode() ? *GetWorld()->GetAuthGameMode()->GetClass()->GetName() : TEXT("none"));
		}
	}
	else
	{
		UE_LOG(LogONEstoreSample, Warning, TEXT("SamplePlayerController: StoreWidgetClass is not set; nothing to show."));
	}

	FInputModeGameAndUI InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	InputMode.SetHideCursorDuringCapture(false);
	SetInputMode(InputMode);
}

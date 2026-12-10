// Copyright One store Co., Ltd.

#include "OneSdkFacadeDemoPlayerController.h"
#include "HomeScreenWidget.h"
#include "SamplePurchaseSubsystem.h"
#include "Components/InputComponent.h"
#include "InputCoreTypes.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

#if PLATFORM_IOS
#include "IOS/IOSApplication.h"
#endif

void AOneSdkFacadeDemoPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalPlayerController())
	{
		return;
	}

#if PLATFORM_IOS
	// The engine reads the safe area insets (notch, Dynamic Island, home bar) only when the screen rotates. A portrait-only app never rotates after
	// start, so the insets stay 0 and the title goes under the status bar even with a SafeZone widget - read them once at start (UIKit runs on the main thread)
	dispatch_async(dispatch_get_main_queue(), ^
	{
		FIOSApplication::UpdateSafeZoneAfterRotation();
	});
#endif

	// Once at app start - configure ONEsdk, connect, process unconfirmed purchases. Before any screen (the home screen shows the store in use)
	if (USamplePurchaseSubsystem* Purchases = USamplePurchaseSubsystem::Get(this))
	{
		Purchases->Start();
	}

	HomeScreen = CreateWidget<UHomeScreenWidget>(this, UHomeScreenWidget::StaticClass());
	if (HomeScreen)
	{
		HomeScreen->AddToViewport();

		FInputModeGameAndUI InputMode;
		InputMode.SetWidgetToFocus(HomeScreen->TakeWidget());
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(InputMode);
		bShowMouseCursor = true;

		// For screenshots and automated checks: -SampleScreen=OneStore starts with that screen
		FString StartScreen;
		if (FParse::Value(FCommandLine::Get(), TEXT("SampleScreen="), StartScreen))
		{
			HomeScreen->OpenScreenByName(StartScreen);
		}
	}
}

void AOneSdkFacadeDemoPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	InputComponent->BindKey(EKeys::Android_Back, IE_Pressed, this, &AOneSdkFacadeDemoPlayerController::OnBackPressed);
}

void AOneSdkFacadeDemoPlayerController::OnBackPressed()
{
	if (USampleScreenBase* Top = USampleScreenBase::GetTopScreen())
	{
		Top->HandleBack();
	}
}

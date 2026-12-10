// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "SampleScreenBase.h"
#include "HomeScreenWidget.generated.h"

/**
 * Start screen - shows the build configuration and leads to the purchase test screen of each store.
 *
 *   [ONEsdk]        SDK version, stores included in the build, the store ONEsdk picked
 *   [결제 테스트]    (purchase test) one button: the store ONEsdk uses in this run, out of ONE store, Google Play and App Store
 *   [Blueprint 데모] (Blueprint demo) opens the screen that builds the same flow with a Blueprint graph (Content/Blueprints/BP_PurchaseExample)
 *
 * ONEsdk is configured and connected by USamplePurchaseSubsystem at app start, not by a screen.
 */
UCLASS()
class UHomeScreenWidget : public USampleScreenBase
{
	GENERATED_BODY()

public:
	/**
	 * For screenshots and automated checks - the launch argument -SampleScreen=<name> opens that screen directly.
	 * OneStore, GooglePlay, AppStore, Blueprint, License (on top of the ONE store screen), Notice (preview of the notice popup)
	 */
	void OpenScreenByName(const FString& Name);

protected:
	virtual FString GetScreenTitle() const override { return TEXT("ONEsdk Sample"); }
	virtual bool HasBackButton() const override { return false; }
	virtual void BuildContent(UVerticalBox* Content) override;
};

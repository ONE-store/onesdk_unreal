// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "StoreTestScreenBase.h"
#include "GooglePlayTestScreen.generated.h"

/**
 * Google Play purchase test - common purchase (UOneSdkPurchase) + Google Play extensions (UPlayStoreExtensions).
 * The Google Play adapter is used in a Flavor GooglePlay build (in an All build ONEsdk core picks the ONE store adapter).
 */
UCLASS()
class UGooglePlayTestScreen : public UStoreTestScreenBase
{
	GENERATED_BODY()

protected:
	virtual FString GetScreenTitle() const override { return TEXT("구글 결제 테스트"); }
	virtual EOneSdkStore GetTargetStore() const override { return EOneSdkStore::GooglePlay; }
	virtual bool IsStoreIncluded() const override { return UOneSdkPurchase::IsGooglePlayIncluded(); }
	virtual FLinearColor GetAccentColor() const override;
	virtual void BuildPurchaseOptionButtons(UUniformGridPanel* Grid) override;
	virtual void BuildExtensionSection(UVerticalBox* Content) override;
};

// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "StoreTestScreenBase.h"
#include "AppStoreTestScreen.generated.h"

/**
 * App Store purchase test - common purchase (UOneSdkPurchase) + App Store extensions (UAppStoreExtensions).
 * Used in iOS builds. ONEsdk iOS purchases with StoreKit 2.
 */
UCLASS()
class UAppStoreTestScreen : public UStoreTestScreenBase
{
	GENERATED_BODY()

protected:
	virtual FString GetScreenTitle() const override { return TEXT("애플 결제 테스트"); }
	virtual EOneSdkStore GetTargetStore() const override { return EOneSdkStore::AppStore; }
	virtual bool IsStoreIncluded() const override { return UOneSdkPurchase::IsAppStoreIncluded(); }
	virtual FLinearColor GetAccentColor() const override;
	virtual void BuildPurchaseOptionButtons(UUniformGridPanel* Grid) override;
	virtual void BuildExtensionSection(UVerticalBox* Content) override;

private:
	/** Syncs with the App Store (AppStore.sync), then queries the purchases of each type again - Apple's "Restore Purchases" button */
	void RestoreFromAppStore();

	/** Shows the refund request sheet for the last purchase */
	void RequestRefund();

	/** Logs whether each queried product supports Family Sharing */
	void LogFamilyShareable();
};

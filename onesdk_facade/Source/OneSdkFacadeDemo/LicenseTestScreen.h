// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "SampleScreenBase.h"
#include "OneStoreExtensions.h"
#include "LicenseTestScreen.generated.h"

/**
 * ONE store app license (ALC) test - QueryLicense (cache allowed) and StrictQueryLicense (checked with the server).
 *
 * The license is a ONE store-only feature, so it is a method of UOneStoreExtensions.
 * The key is the ONE store license key in the project settings (ONEsdk > Android Store Profiles > ONE store > One Store Public Key).
 * StoreActionRequired (sign-in 10, update 11, service off 1010) is resolved the same way as for purchases, then the check runs again.
 */
UCLASS()
class ULicenseTestScreen : public USampleScreenBase
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;
	virtual FString GetScreenTitle() const override { return TEXT("앱 라이선스 (ALC)"); }
	virtual void BuildContent(UVerticalBox* Content) override;

private:
	UPROPERTY()
	TObjectPtr<UButton> Button_Query;

	UPROPERTY()
	TObjectPtr<UButton> Button_StrictQuery;

	bool bIsQuerying = false;

	void QueryLicense(bool bStrict);
	void OnLicenseResult(const FOneStoreLicenseResult& Result, bool bStrict);
	void UpdateButtonStates();
};

// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "SampleScreenBase.h"
#include "OssLicenseTestScreen.generated.h"

class FUniqueNetId;

/**
 * App license (ALC) test, opened from the ONE store screen like the facade sample's ALC popup.
 *
 *   [ONE store extension] 라이선스 확인 / Strict 라이선스 확인 - IONEstoreCommerceExtensions::QueryAppLicense (queryLicense /
 *                         strictQueryLicense), raw license + signature
 *   [Online Subsystem]    the same check through the engine interfaces: IOnlineEntitlements::QueryEntitlements
 *                         + IOnlineIdentity::GetUserPrivilege(CanPlay)
 *
 * The license key comes from Project Settings > ONE store Online Subsystem (packaged with bEnableAppLicenseCheck).
 */
UCLASS()
class ONESTOREIAPOSSDEMO_API UOssLicenseTestScreen : public USampleScreenBase
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual FText GetScreenTitle() const override;
	virtual void BuildContent(UVerticalBox* Content) override;

private:
	void QueryLicense(bool bStrict);
	void QueryEntitlements();
	void OnQueryEntitlementsComplete(bool bWasSuccessful, const FUniqueNetId& UserId, const FString& Namespace, const FString& Error);
	void UpdateButtonStates();

	UPROPERTY()
	TObjectPtr<UButton> Button_QueryLicense;

	UPROPERTY()
	TObjectPtr<UButton> Button_StrictQueryLicense;

	bool bIsQuerying = false;
	FDelegateHandle EntitlementsCompleteHandle;
};

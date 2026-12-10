// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "StoreTestScreenBase.h"
#include "OneStoreExtensions.h"
#include "OneStoreTestScreen.generated.h"

/**
 * ONE store purchase test - common purchase (UOneSdkPurchase) + ONE store extensions (UOneStoreExtensions).
 */
UCLASS()
class UOneStoreTestScreen : public UStoreTestScreenBase
{
	GENERATED_BODY()

protected:
	virtual FString GetScreenTitle() const override { return TEXT("원스토어 결제 테스트"); }
	virtual EOneSdkStore GetTargetStore() const override { return EOneSdkStore::OneStore; }
	virtual bool IsStoreIncluded() const override { return UOneSdkPurchase::IsOneStoreIncluded(); }
	virtual FLinearColor GetAccentColor() const override;
	virtual void BuildPurchaseOptionButtons(UUniformGridPanel* Grid) override;
	virtual void BuildExtensionSection(UVerticalBox* Content) override;

private:
	/** Queries the legacy monthly plan (AUTO) purchases and reserves or undoes the cancellation of the first one */
	void ManageRecurring(EOneStoreRecurringAction Action);

	void LogOneStoreResult(const FString& Tag, const FOneStoreResult& Result);
};

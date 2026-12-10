// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "OneSdkPurchaseTypes.h"
#include "OneSdkPurchaseSubsystem.generated.h"

/**
 * Where Blueprints receive purchases made outside the app - forwards UOneSdkPurchase::OnPurchasesUpdated() as is.
 * Get Game Instance Subsystem(OneSdkPurchaseSubsystem) → Bind Event to On Purchases Updated
 */
UCLASS()
class ONESDK_API UOneSdkPurchaseSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Purchases completed outside the app or after pending - grant and confirm them the same way as a Purchase result */
	UPROPERTY(BlueprintAssignable, Category = "ONEsdk|Purchase")
	FOneSdkPurchasesUpdatedDynamic OnPurchasesUpdated;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	FDelegateHandle Handle;
	void Relay(const FOneSdkPurchasesResult& Result);
};

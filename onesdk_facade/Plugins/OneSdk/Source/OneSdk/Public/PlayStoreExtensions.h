// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "OneSdkPurchaseTypes.h"
#include "PlayStoreExtensions.generated.h"

/**
 * Features only Google Play has - Java storeExtensions(GooglePlayExtensions.class).
 * When Google Play is not in the build or not the active store, IsAvailable() is false and calls do nothing.
 */
UCLASS()
class ONESDK_API UPlayStoreExtensions : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Whether Google Play extensions are available - Google Play is in the build and is the active store */
	UFUNCTION(BlueprintPure, Category = "ONEsdk|Google Play")
	static bool IsAvailable();

	/** obfuscatedAccountId sent with the purchase (FGooglePlayPurchaseOptions). Empty if none */
	UFUNCTION(BlueprintPure, Category = "ONEsdk|Google Play")
	static FString AccountId(const FOneSdkPurchaseData& Purchase);

	/** obfuscatedProfileId sent with the purchase. Empty if none */
	UFUNCTION(BlueprintPure, Category = "ONEsdk|Google Play")
	static FString ProfileId(const FOneSdkPurchaseData& Purchase);
};

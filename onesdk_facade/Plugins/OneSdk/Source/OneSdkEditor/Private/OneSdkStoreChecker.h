// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "OneSdkSettings.h"

/** One check result */
struct FOneSdkCheckItem
{
	enum class ESeverity : uint8
	{
		Ok,
		Warning,
		Error,
	};

	ESeverity Severity;
	FString Text;
};

/**
 * Release check: whether a store build can be made with the store profile and the ONEsdk settings.
 * Shared by the Release Check and release Build buttons in Project Settings and by OneSdkApplyStore -Check. Never reads password values, only whether they exist
 */
struct FOneSdkStoreChecker
{
	/** Android store build with the store's profile */
	static TArray<FOneSdkCheckItem> Check(EOneSdkFlavor Flavor);

	/** iOS build (App Store) with the iOS store profile */
	static TArray<FOneSdkCheckItem> CheckIos();

	static bool HasErrors(const TArray<FOneSdkCheckItem>& Items);

	/** Editor: writes to the ONEsdk Message Log and opens it */
	static void ReportToMessageLog(EOneSdkFlavor Flavor, const TArray<FOneSdkCheckItem>& Items);
	static void ReportIosToMessageLog(const TArray<FOneSdkCheckItem>& Items);
};

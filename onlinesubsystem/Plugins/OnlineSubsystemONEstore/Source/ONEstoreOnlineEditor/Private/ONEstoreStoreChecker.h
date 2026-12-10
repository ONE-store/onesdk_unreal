// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "ONEstoreAndroidStoreSwitcher.h"

/** One check result */
struct FONEstoreCheckItem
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
 * Release check: whether a store build can be made with the store profile and the plugin settings.
 * Shared by Release Check and Build Release AAB in Project Settings and by ONEstoreApplyStore -Check. Never reads password values, only whether they exist
 */
struct FONEstoreStoreChecker
{
	static TArray<FONEstoreCheckItem> Check(EONEstoreAndroidStore Store);

	static bool HasErrors(const TArray<FONEstoreCheckItem>& Items);

	/** Name of the Message Log listing (Window > Message Log > ONE store) */
	static const TCHAR* MessageLogName() { return TEXT("ONEstoreOnline"); }

	/** Editor: writes to the ONE store Message Log and opens it */
	static void ReportToMessageLog(EONEstoreAndroidStore Store, const TArray<FONEstoreCheckItem>& Items);
};

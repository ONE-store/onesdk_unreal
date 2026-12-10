// Copyright One store Co., Ltd.

#include "OneSdkApplyStoreCommandlet.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "OneSdkIosApplier.h"
#include "OneSdkStoreApplier.h"
#include "OneSdkStoreChecker.h"

DEFINE_LOG_CATEGORY_STATIC(LogOneSdkApplyStore, Log, All);

UOneSdkApplyStoreCommandlet::UOneSdkApplyStoreCommandlet()
{
	IsClient = false;
	IsServer = false;
	IsEditor = true;
	LogToConsole = true;
}

namespace
{
	// Logs the check results. False when there are errors
	bool LogCheck(const TArray<FOneSdkCheckItem>& Items, const FString& Store)
	{
		for (const FOneSdkCheckItem& Item : Items)
		{
			switch (Item.Severity)
			{
			case FOneSdkCheckItem::ESeverity::Error:	UE_LOG(LogOneSdkApplyStore, Error, TEXT("Check: %s"), *Item.Text); break;
			case FOneSdkCheckItem::ESeverity::Warning:	UE_LOG(LogOneSdkApplyStore, Warning, TEXT("Check: %s"), *Item.Text); break;
			default:									UE_LOG(LogOneSdkApplyStore, Display, TEXT("Check: %s"), *Item.Text); break;
			}
		}
		if (FOneSdkStoreChecker::HasErrors(Items))
		{
			UE_LOG(LogOneSdkApplyStore, Error, TEXT("Release check failed (%s)"), *Store);
			return false;
		}
		return true;
	}

	// iOS: the one store profile, written to the project
	int32 ApplyAppStore(const FString& Params, const FString& Store)
	{
		FString ArgsFile;
		if (FParse::Value(*Params, TEXT("ArgsFile="), ArgsFile))
		{
			UE_LOG(LogOneSdkApplyStore, Error, TEXT("-ArgsFile is for the Android stores. The iOS store profile is written to the project"));
			return 1;
		}
		if (FParse::Param(*Params, TEXT("Check")) && !LogCheck(FOneSdkStoreChecker::CheckIos(), Store))
		{
			return 1;
		}

		TArray<FString> Log;
		const bool bOk = FOneSdkIosApplier::Apply(Log);
		for (const FString& Line : Log)
		{
			UE_LOG(LogOneSdkApplyStore, Display, TEXT("%s"), *Line);
		}
		if (!bOk)
		{
			UE_LOG(LogOneSdkApplyStore, Error, TEXT("Failed to apply the store (%s)"), *Store);
			return 1;
		}
		// The build reads the project settings, so make sure they now match
		const TArray<FString> Mismatches = FOneSdkIosApplier::FindMismatches();
		if (!Mismatches.IsEmpty())
		{
			UE_LOG(LogOneSdkApplyStore, Error, TEXT("The iOS project settings still differ from the profile: %s"), *FString::Join(Mismatches, TEXT(", ")));
			return 1;
		}
		UE_LOG(LogOneSdkApplyStore, Display, TEXT("Store applied (%s)"), *Store);
		return 0;
	}
}

int32 UOneSdkApplyStoreCommandlet::Main(const FString& Params)
{
	FString Store;
	FParse::Value(*Params, TEXT("Store="), Store);
	if (Store.Equals(TEXT("AppStore"), ESearchCase::IgnoreCase))
	{
		return ApplyAppStore(Params, Store);
	}

	const int64 Value = StaticEnum<EOneSdkFlavor>()->GetValueByNameString(Store);
	if (Value == INDEX_NONE)
	{
		UE_LOG(LogOneSdkApplyStore, Error, TEXT("Pass -Store=OneStore|GooglePlay|All|AppStore (got '%s')"), *Store);
		return 1;
	}
	const EOneSdkFlavor Flavor = static_cast<EOneSdkFlavor>(Value);

	if (FParse::Param(*Params, TEXT("Check")) && !LogCheck(FOneSdkStoreChecker::Check(Flavor), Store))
	{
		return 1;
	}

	TArray<FString> Log;
	FString ArgsFile;
	bool bOk;
	if (FParse::Value(*Params, TEXT("ArgsFile="), ArgsFile))
	{
		// The build script restores these from Intermediate/OneSdkStoreBackup after the build
		FOneSdkStoreApplier::BackupLocalFiles();
		FString Args;
		bOk = FOneSdkStoreApplier::BuildOverrideArgs(Flavor, Args, Log)
			&& FFileHelper::SaveStringToFile(Args, *ArgsFile, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	}
	else
	{
		bOk = FOneSdkStoreApplier::Apply(Flavor, Log);
	}

	for (const FString& Line : Log)
	{
		UE_LOG(LogOneSdkApplyStore, Display, TEXT("%s"), *Line);
	}
	if (!bOk)
	{
		UE_LOG(LogOneSdkApplyStore, Error, TEXT("Failed to apply the store (%s)"), *Store);
		return 1;
	}
	UE_LOG(LogOneSdkApplyStore, Display, TEXT("Store applied (%s)"), *Store);
	return 0;
}

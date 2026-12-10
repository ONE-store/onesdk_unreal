// Copyright One store Co., Ltd.

#include "ONEstoreApplyStoreCommandlet.h"
#include "ONEstoreAndroidStoreSwitcher.h"
#include "ONEstoreStoreApplier.h"
#include "ONEstoreStoreChecker.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(ONEstoreApplyStoreCommandlet)

DEFINE_LOG_CATEGORY_STATIC(LogONEstoreApplyStore, Log, All);

UONEstoreApplyStoreCommandlet::UONEstoreApplyStoreCommandlet()
{
	IsClient = false;
	IsServer = false;
	IsEditor = true;
	LogToConsole = true;
}

int32 UONEstoreApplyStoreCommandlet::Main(const FString& Params)
{
	FString StoreArg;
	FParse::Value(*Params, TEXT("Store="), StoreArg);
	EONEstoreAndroidStore Store = EONEstoreAndroidStore::Unknown;
	if (StoreArg.Equals(TEXT("ONEstore"), ESearchCase::IgnoreCase))
	{
		Store = EONEstoreAndroidStore::ONEstore;
	}
	else if (StoreArg.Equals(TEXT("GooglePlay"), ESearchCase::IgnoreCase))
	{
		Store = EONEstoreAndroidStore::GooglePlay;
	}
	if (Store == EONEstoreAndroidStore::Unknown)
	{
		UE_LOG(LogONEstoreApplyStore, Error, TEXT("Pass -Store=ONEstore|GooglePlay (got '%s')"), *StoreArg);
		return 1;
	}

	if (FParse::Param(*Params, TEXT("Check")))
	{
		const TArray<FONEstoreCheckItem> Items = FONEstoreStoreChecker::Check(Store);
		for (const FONEstoreCheckItem& Item : Items)
		{
			switch (Item.Severity)
			{
			case FONEstoreCheckItem::ESeverity::Error:		UE_LOG(LogONEstoreApplyStore, Error, TEXT("Check: %s"), *Item.Text); break;
			case FONEstoreCheckItem::ESeverity::Warning:	UE_LOG(LogONEstoreApplyStore, Warning, TEXT("Check: %s"), *Item.Text); break;
			default:										UE_LOG(LogONEstoreApplyStore, Display, TEXT("Check: %s"), *Item.Text); break;
			}
		}
		if (FONEstoreStoreChecker::HasErrors(Items))
		{
			UE_LOG(LogONEstoreApplyStore, Error, TEXT("Release check failed (%s)"), *StoreArg);
			return 1;
		}
	}

	TArray<FString> Log;
	FString ArgsFile;
	bool bOk;
	if (FParse::Value(*Params, TEXT("ArgsFile="), ArgsFile))
	{
		// The build script restores these from Intermediate/ONEstoreStoreBackup after the build
		FONEstoreStoreApplier::BackupLocalFiles();
		TArray<FString> Args;
		bOk = FONEstoreStoreApplier::BuildOverrideArgs(Store, Args, Log)
			&& FFileHelper::SaveStringToFile(FString::Join(Args, TEXT(" ")), *ArgsFile, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	}
	else
	{
		bOk = FONEstoreStoreApplier::Apply(Store, Log);
	}

	for (const FString& Line : Log)
	{
		UE_LOG(LogONEstoreApplyStore, Display, TEXT("%s"), *Line);
	}
	if (!bOk)
	{
		UE_LOG(LogONEstoreApplyStore, Error, TEXT("Failed to apply the store (%s)"), *StoreArg);
		return 1;
	}
	UE_LOG(LogONEstoreApplyStore, Display, TEXT("Store applied (%s)"), *StoreArg);
	return 0;
}

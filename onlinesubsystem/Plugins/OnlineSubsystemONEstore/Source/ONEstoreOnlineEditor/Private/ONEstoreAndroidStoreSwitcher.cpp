// Copyright One store Co., Ltd.

#include "ONEstoreAndroidStoreSwitcher.h"
#include "ONEstoreRuntimeSettings.h"
#include "AndroidRuntimeSettings.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

DEFINE_LOG_CATEGORY_STATIC(LogONEstoreStoreSwitch, Log, All);

namespace
{
	// Saves only this flag. TryUpdateDefaultConfigFile would write every property of the object, including signing passwords that
	// the editor loaded from Config/UserEngine.ini, into the committed DefaultEngine.ini
	void SaveGooglePlaySupportFlag(UAndroidRuntimeSettings* AndroidSettings)
	{
		const FProperty* Property = UAndroidRuntimeSettings::StaticClass()->FindPropertyByName(GET_MEMBER_NAME_CHECKED(UAndroidRuntimeSettings, bEnableGooglePlaySupport));
		check(Property);
		AndroidSettings->UpdateSinglePropertyInConfigFile(Property, AndroidSettings->GetDefaultConfigFilename());
	}

	// Every comment line the switcher writes starts with this so it can be removed again.
	const TCHAR* const ManagedCommentPrefix = TEXT("; [ONEstore StoreSwitch]");

	const TCHAR* const ManagedSections[] =
	{
		TEXT("OnlineSubsystem"),
		TEXT("OnlineSubsystemONEstore"),
		TEXT("OnlineSubsystemGooglePlay.Store")
	};

	bool ParseSectionHeader(const FString& Line, FString& OutName)
	{
		FString Trimmed = Line.TrimStartAndEnd();
		if (Trimmed.Len() >= 2 && Trimmed[0] == TEXT('[') && Trimmed[Trimmed.Len() - 1] == TEXT(']'))
		{
			OutName = Trimmed.Mid(1, Trimmed.Len() - 2).TrimStartAndEnd();
			return true;
		}
		return false;
	}
}

const TCHAR* FONEstoreAndroidStoreSwitcher::StoreName(EONEstoreAndroidStore Store)
{
	switch (Store)
	{
	case EONEstoreAndroidStore::GooglePlay: return TEXT("GooglePlay");
	case EONEstoreAndroidStore::ONEstore:   return TEXT("ONEstore");
	default:                                return TEXT("Unknown");
	}
}

FString FONEstoreAndroidStoreSwitcher::GetAndroidEngineIniPath()
{
	return FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("Android"), TEXT("AndroidEngine.ini"));
}

FString FONEstoreAndroidStoreSwitcher::GetVariantIniPath(EONEstoreAndroidStore Store)
{
	return FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("Android"), FString::Printf(TEXT("AndroidEngine.%s.ini"), StoreName(Store)));
}

bool FONEstoreAndroidStoreSwitcher::IsManagedSection(const FString& SectionName)
{
	for (const TCHAR* Managed : ManagedSections)
	{
		if (SectionName.Equals(Managed, ESearchCase::IgnoreCase))
		{
			return true;
		}
	}
	return false;
}

namespace
{
	// The settings page asks several times per frame; reading the ini once every half second is enough. Writes invalidate it
	struct FDetectCache
	{
		double Time = -1.0;
		EONEstoreAndroidStore Store = EONEstoreAndroidStore::Unknown;
		FString Detail;
	};
	FDetectCache DetectCache;
}

void FONEstoreAndroidStoreSwitcher::InvalidateCache()
{
	DetectCache.Time = -1.0;
}

EONEstoreAndroidStore FONEstoreAndroidStoreSwitcher::DetectCurrentStore(FString* OutDetail)
{
	const double Now = FPlatformTime::Seconds();
	if (DetectCache.Time < 0.0 || Now - DetectCache.Time > 0.5)
	{
		DetectCache.Store = DetectCurrentStoreUncached(&DetectCache.Detail);
		DetectCache.Time = Now;
	}
	if (OutDetail) { *OutDetail = DetectCache.Detail; }
	return DetectCache.Store;
}

EONEstoreAndroidStore FONEstoreAndroidStoreSwitcher::DetectCurrentStoreUncached(FString* OutDetail)
{
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *GetAndroidEngineIniPath()))
	{
		if (OutDetail) { *OutDetail = TEXT("Config/Android/AndroidEngine.ini not found - engine default (GooglePlay) applies"); }
		return EONEstoreAndroidStore::GooglePlay;
	}

	TArray<FString> Lines;
	Text.ParseIntoArrayLines(Lines, /*bCullEmpty*/ false);
	FString Section;
	FString Value;
	for (const FString& Line : Lines)
	{
		FString Header;
		if (ParseSectionHeader(Line, Header))
		{
			Section = Header;
			continue;
		}
		if (Section.Equals(TEXT("OnlineSubsystem"), ESearchCase::IgnoreCase))
		{
			FString Key, Val;
			if (Line.TrimStartAndEnd().Split(TEXT("="), &Key, &Val) && Key.TrimStartAndEnd().Equals(TEXT("DefaultPlatformService"), ESearchCase::IgnoreCase))
			{
				Value = Val.TrimStartAndEnd(); // last one wins, like the config system
			}
		}
	}

	if (Value.IsEmpty())
	{
		if (OutDetail) { *OutDetail = TEXT("DefaultPlatformService not set in Config/Android/AndroidEngine.ini - engine default (GooglePlay) applies"); }
		return EONEstoreAndroidStore::GooglePlay;
	}
	if (OutDetail) { *OutDetail = FString::Printf(TEXT("DefaultPlatformService=%s"), *Value); }
	if (Value.Equals(TEXT("ONEstore"), ESearchCase::IgnoreCase))  { return EONEstoreAndroidStore::ONEstore; }
	if (Value.Equals(TEXT("GooglePlay"), ESearchCase::IgnoreCase)) { return EONEstoreAndroidStore::GooglePlay; }
	return EONEstoreAndroidStore::Unknown;
}

FString FONEstoreAndroidStoreSwitcher::BuildManagedBlock(EONEstoreAndroidStore Store)
{
	const bool bONEstore = Store == EONEstoreAndroidStore::ONEstore;
	FString Block;
	Block += FString::Printf(TEXT("%s ==== Android store: %s ====\n"), ManagedCommentPrefix, StoreName(Store));
	Block += FString::Printf(TEXT("%s Written by Project Settings > Plugins > ONE store Online Subsystem > Store Profiles > Apply Store,\n"), ManagedCommentPrefix);
	Block += FString::Printf(TEXT("%s or by Plugins/OnlineSubsystemONEstore/Scripts/PackageForStore.ps1. Re-run those instead of editing by hand.\n"), ManagedCommentPrefix);
	Block += TEXT("[OnlineSubsystem]\n");
	Block += FString::Printf(TEXT("DefaultPlatformService=%s\n"), StoreName(Store));
	Block += FString::Printf(TEXT("NativePlatformService=%s\n"), StoreName(Store));
	if (bONEstore)
	{
		Block += TEXT("+AdditionalModulesToLoad=OnlineSubsystemONEstore\n");
	}
	Block += TEXT("\n[OnlineSubsystemONEstore]\n");
	Block += bONEstore ? TEXT("bEnabled=true\n") : TEXT("bEnabled=false\n");
	Block += TEXT("\n");
	Block += FString::Printf(TEXT("%s GooglePlay IAP adds com.android.vending.BILLING and the Play Billing library; only one store may own IAP.\n"), ManagedCommentPrefix);
	Block += TEXT("[OnlineSubsystemGooglePlay.Store]\n");
	Block += bONEstore ? TEXT("bSupportsInAppPurchasing=false\n") : TEXT("bSupportsInAppPurchasing=true\n");
	Block += FString::Printf(TEXT("%s ==== end ====\n"), ManagedCommentPrefix);
	return Block;
}

FString FONEstoreAndroidStoreSwitcher::StripManagedContent(const FString& IniText)
{
	TArray<FString> Lines;
	IniText.Replace(TEXT("\r\n"), TEXT("\n")).ParseIntoArray(Lines, TEXT("\n"), /*bCullEmpty*/ false);

	TArray<FString> Kept;
	bool bInManagedSection = false;
	for (const FString& Line : Lines)
	{
		if (Line.StartsWith(ManagedCommentPrefix))
		{
			continue;
		}
		FString Header;
		if (ParseSectionHeader(Line, Header))
		{
			bInManagedSection = IsManagedSection(Header);
			if (bInManagedSection)
			{
				continue;
			}
		}
		if (!bInManagedSection)
		{
			Kept.Add(Line);
		}
	}

	// Collapse the tail so the managed block is separated by exactly one blank line.
	while (Kept.Num() > 0 && Kept.Last().TrimStartAndEnd().IsEmpty())
	{
		Kept.Pop();
	}
	FString Result = FString::Join(Kept, TEXT("\n"));
	if (!Result.IsEmpty())
	{
		Result += TEXT("\n\n");
	}
	return Result;
}

bool FONEstoreAndroidStoreSwitcher::WriteTextFile(const FString& Path, const FString& Text, FONEstoreStoreSwitchReport& Report)
{
	IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
	if (PlatformFile.FileExists(*Path) && PlatformFile.IsReadOnly(*Path))
	{
		// Checked in under source control without checkout: make it writable and say so.
		PlatformFile.SetReadOnly(*Path, false);
		Report.Warnings.Add(FString::Printf(TEXT("%s was read-only; cleared the flag (check it out in source control)"), *FPaths::ConvertRelativePathToFull(Path)));
	}
	InvalidateCache();
	if (!FFileHelper::SaveStringToFile(Text, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		Report.Error = FString::Printf(TEXT("Could not write %s"), *FPaths::ConvertRelativePathToFull(Path));
		return false;
	}
	return true;
}

FONEstoreStoreSwitchReport FONEstoreAndroidStoreSwitcher::SwitchTo(EONEstoreAndroidStore Store)
{
	FONEstoreStoreSwitchReport Report;
	if (Store == EONEstoreAndroidStore::Unknown)
	{
		Report.Error = TEXT("Unknown store");
		return Report;
	}

	// 1) Config/Android/AndroidEngine.ini — keep the user's other sections, replace ours.
	const FString IniPath = GetAndroidEngineIniPath();
	FString Existing;
	FFileHelper::LoadFileToString(Existing, *IniPath); // missing file is fine
	const FString NewText = StripManagedContent(Existing) + BuildManagedBlock(Store);
	if (!WriteTextFile(IniPath, NewText, Report))
	{
		return Report;
	}
	Report.Changes.Add(FString::Printf(TEXT("Config/Android/AndroidEngine.ini -> DefaultPlatformService=%s, [OnlineSubsystemGooglePlay.Store] bSupportsInAppPurchasing=%s"),
		StoreName(Store), Store == EONEstoreAndroidStore::ONEstore ? TEXT("false") : TEXT("true")));

	// 2) Variant files for Scripts/PackageForStore.ps1 (both, so CI can build either store from this checkout).
	for (EONEstoreAndroidStore Variant : { EONEstoreAndroidStore::GooglePlay, EONEstoreAndroidStore::ONEstore })
	{
		if (!WriteTextFile(GetVariantIniPath(Variant), BuildManagedBlock(Variant), Report))
		{
			return Report;
		}
	}
	Report.Changes.Add(TEXT("Config/Android/AndroidEngine.GooglePlay.ini / AndroidEngine.ONEstore.ini written (used by Scripts/PackageForStore.ps1)"));

	// 3) DefaultEngine.ini flags that only make sense for one store.
	if (Store == EONEstoreAndroidStore::ONEstore)
	{
		UAndroidRuntimeSettings* AndroidSettings = GetMutableDefault<UAndroidRuntimeSettings>();
		if (AndroidSettings->bEnableGooglePlaySupport)
		{
			AndroidSettings->bEnableGooglePlaySupport = false;
			SaveGooglePlaySupportFlag(AndroidSettings);
			Report.Changes.Add(TEXT("Android: Enable Google Play Support=False (Play Games Services has no ONE store counterpart)"));
		}
	}
	else if (Store == EONEstoreAndroidStore::GooglePlay)
	{
		// FOnlineSubsystemGooglePlay::IsEnabled() and the Google Play UPL (Play Billing library, IAP thunks) are gated on this flag.
		UAndroidRuntimeSettings* AndroidSettings = GetMutableDefault<UAndroidRuntimeSettings>();
		if (!AndroidSettings->bEnableGooglePlaySupport)
		{
			AndroidSettings->bEnableGooglePlaySupport = true;
			SaveGooglePlaySupportFlag(AndroidSettings);
			Report.Changes.Add(TEXT("Android: Enable Google Play Support=True (required by OnlineSubsystemGooglePlay)"));
		}
	}

	Report.Warnings.Append(Validate(Store));
	Report.bSucceeded = true;

	UE_LOG(LogONEstoreStoreSwitch, Display, TEXT("Android build switched to %s"), StoreName(Store));
	for (const FString& Change : Report.Changes) { UE_LOG(LogONEstoreStoreSwitch, Display, TEXT("  %s"), *Change); }
	for (const FString& Warning : Report.Warnings) { UE_LOG(LogONEstoreStoreSwitch, Warning, TEXT("  %s"), *Warning); }
	return Report;
}

TArray<FString> FONEstoreAndroidStoreSwitcher::Validate(EONEstoreAndroidStore Store)
{
	TArray<FString> Warnings;
	const UAndroidRuntimeSettings* AndroidSettings = GetDefault<UAndroidRuntimeSettings>();
	if (AndroidSettings->PackageName.IsEmpty() || AndroidSettings->PackageName.Contains(TEXT("[PROJECT]")))
	{
		Warnings.Add(TEXT("Android Package Name is not set - it must match the package registered in the store console"));
	}

	if (Store == EONEstoreAndroidStore::ONEstore)
	{
		const UONEstoreRuntimeSettings* Settings = GetDefault<UONEstoreRuntimeSettings>();
		if (Settings->LicenseKey.IsEmpty())
		{
			Warnings.Add(TEXT("ONE store License Key is empty - paste the license key from the ONE store Developer Center (app > Licenses) (required for ALC, recommended for IAP)"));
		}
		if (Settings->bEnableAppLicenseCheck && Settings->LicenseKey.IsEmpty())
		{
			Warnings.Add(TEXT("App License Check is enabled but License Key is empty - AppLicenseChecker needs the public key"));
		}
		if (AndroidSettings->bEnableGooglePlaySupport)
		{
			Warnings.Add(TEXT("Enable Google Play Support is still True"));
		}
	}
	else if (Store == EONEstoreAndroidStore::GooglePlay)
	{
		FString GooglePlayLicenseKey;
		GConfig->GetString(TEXT("/Script/AndroidRuntimeSettings.AndroidRuntimeSettings"), TEXT("GooglePlayLicenseKey"), GooglePlayLicenseKey, GEngineIni);
		if (GooglePlayLicenseKey.IsEmpty())
		{
			Warnings.Add(TEXT("Google Play License Key is empty (Project Settings > Android > Google Play Services)"));
		}
		if (!AndroidSettings->bEnableGooglePlaySupport)
		{
			Warnings.Add(TEXT("Enable Google Play Support is False - OnlineSubsystemGooglePlay will not start (Project Settings > Android > Google Play Services)"));
		}
	}
	return Warnings;
}

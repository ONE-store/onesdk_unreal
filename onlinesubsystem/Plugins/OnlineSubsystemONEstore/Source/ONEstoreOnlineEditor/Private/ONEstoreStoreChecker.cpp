// Copyright One store Co., Ltd.

#include "ONEstoreStoreChecker.h"
#include "ONEstorePluginConflict.h"
#include "ONEstoreRuntimeSettings.h"
#include "ONEstoreStoreApplier.h"
#include "AndroidRuntimeSettings.h"
#include "Dom/JsonObject.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Logging/MessageLog.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

#define LOCTEXT_NAMESPACE "ONEstoreStoreChecker"

namespace
{
	using ESeverity = FONEstoreCheckItem::ESeverity;

	FString CheckStoreLabel(EONEstoreAndroidStore Store)
	{
		return Store == EONEstoreAndroidStore::GooglePlay ? TEXT("Google Play") : TEXT("ONE store");
	}

	// The profile value if set, otherwise the current Android setting: the value packaging for that store will use
	FString Effective(const FString& ProfileValue, const FString& Current)
	{
		return ProfileValue.IsEmpty() ? Current : ProfileValue;
	}

	// Google Play builds turn the plugin off in the .uproject while the game target builds. That needs "Optional": true,
	// otherwise the packaged game fails to start (PackageForStore.ps1 refuses to build)
	bool IsPluginOptionalInProject(FString& OutProblem)
	{
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *FPaths::GetProjectFilePath()))
		{
			OutProblem = TEXT("Cannot read the .uproject");
			return false;
		}
		TSharedPtr<FJsonObject> Root;
		if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root.IsValid())
		{
			OutProblem = TEXT("Cannot parse the .uproject");
			return false;
		}
		const TArray<TSharedPtr<FJsonValue>>* Plugins = nullptr;
		if (Root->TryGetArrayField(TEXT("Plugins"), Plugins))
		{
			for (const TSharedPtr<FJsonValue>& Value : *Plugins)
			{
				const TSharedPtr<FJsonObject> Plugin = Value->AsObject();
				FString Name;
				if (Plugin.IsValid() && Plugin->TryGetStringField(TEXT("Name"), Name) && Name == TEXT("OnlineSubsystemONEstore"))
				{
					bool bOptional = false;
					Plugin->TryGetBoolField(TEXT("Optional"), bOptional);
					if (!bOptional)
					{
						OutProblem = TEXT("The .uproject entry for OnlineSubsystemONEstore needs \"Optional\": true, so a Google Play build can leave the plugin out");
					}
					return bOptional;
				}
			}
		}
		OutProblem = TEXT("OnlineSubsystemONEstore is not listed in the .uproject Plugins");
		return false;
	}
}

TArray<FONEstoreCheckItem> FONEstoreStoreChecker::Check(EONEstoreAndroidStore Store)
{
	const UONEstoreRuntimeSettings* Settings = GetDefault<UONEstoreRuntimeSettings>();
	const FONEstoreStoreProfile& Profile = FONEstoreStoreApplier::GetProfile(Store);
	const UAndroidRuntimeSettings* AndroidSettings = GetDefault<UAndroidRuntimeSettings>();
	const bool bONEstore = Store == EONEstoreAndroidStore::ONEstore;

	TArray<FONEstoreCheckItem> Items;
	auto Add = [&Items](ESeverity Severity, const FString& Text) { Items.Add({ Severity, Text }); };

	// The other ONE store plugin in the same project: the build is refused by the module rules
	if (FONEstorePluginConflict::IsOtherPluginEnabled())
	{
		Add(ESeverity::Error, FONEstorePluginConflict::Message().ToString());
	}

	// App info
	const FString PackageName = Effective(Profile.PackageName, AndroidSettings->PackageName);
	if (PackageName.IsEmpty() || PackageName.Contains(TEXT("[PROJECT]")))
	{
		Add(ESeverity::Error, TEXT("No package name. Set Package Name in the store profile (it must match the package registered in the store console)"));
	}
	else if (Profile.PackageName.IsEmpty())
	{
		Add(ESeverity::Warning, FString::Printf(TEXT("The profile has no package name, so the Android setting (%s) is used"), *PackageName));
	}
	else
	{
		Add(ESeverity::Ok, FString::Printf(TEXT("Package name %s, app name %s"), *PackageName, *Effective(Profile.AppName, AndroidSettings->ApplicationDisplayName)));
	}

	const int32 VersionCode = Profile.VersionCode > 0 ? Profile.VersionCode : AndroidSettings->StoreVersion;
	const FString VersionName = Effective(Profile.VersionName, AndroidSettings->VersionDisplayName);
	Add(VersionName.IsEmpty() ? ESeverity::Warning : ESeverity::Ok,
		FString::Printf(TEXT("Version code %d, version name %s. The version code must be higher than the one already uploaded to the store"), VersionCode, VersionName.IsEmpty() ? TEXT("(none)") : *VersionName));

	// Empty fields mean "leave unchanged", so a value set only in the other profile stays when switching back from that store
	const FONEstoreStoreProfile& Other = FONEstoreStoreApplier::GetProfile(bONEstore ? EONEstoreAndroidStore::GooglePlay : EONEstoreAndroidStore::ONEstore);
	TArray<FString> Missing;
	auto CheckPair = [&Missing](const TCHAR* Name, bool bHere, bool bThere)
	{
		if (!bHere && bThere)
		{
			Missing.Add(Name);
		}
	};
	CheckPair(TEXT("Package Name"), !Profile.PackageName.IsEmpty(), !Other.PackageName.IsEmpty());
	CheckPair(TEXT("App Name"), !Profile.AppName.IsEmpty(), !Other.AppName.IsEmpty());
	CheckPair(TEXT("Icon"), !Profile.Icon.FilePath.IsEmpty(), !Other.Icon.FilePath.IsEmpty());
	CheckPair(TEXT("Key Store"), !Profile.KeyStore.IsEmpty(), !Other.KeyStore.IsEmpty());
	CheckPair(TEXT("Key Alias"), !Profile.KeyAlias.IsEmpty(), !Other.KeyAlias.IsEmpty());
	CheckPair(TEXT("Version Code"), Profile.VersionCode > 0, Other.VersionCode > 0);
	CheckPair(TEXT("Version Name"), !Profile.VersionName.IsEmpty(), !Other.VersionName.IsEmpty());
	CheckPair(TEXT("Target Sdk Version"), Profile.TargetSdkVersion > 0, Other.TargetSdkVersion > 0);
	if (!Missing.IsEmpty())
	{
		Add(ESeverity::Warning, FString::Printf(TEXT("Set only in the other store profile: %s. That value stays when switching to this store, so set it in this profile too"), *FString::Join(Missing, TEXT(", "))));
	}

	// Icon source
	if (!Profile.Icon.FilePath.IsEmpty())
	{
		const FString IconPath = FPaths::IsRelative(Profile.Icon.FilePath) ? FPaths::ProjectDir() / Profile.Icon.FilePath : Profile.Icon.FilePath;
		FImage Icon;
		if (!FImageUtils::LoadImage(*IconPath, Icon))
		{
			Add(ESeverity::Error, FString::Printf(TEXT("Cannot read the icon source: %s"), *Profile.Icon.FilePath));
		}
		else if (Icon.SizeX != Icon.SizeY || Icon.SizeX < 192)
		{
			Add(ESeverity::Error, FString::Printf(TEXT("The icon source must be square and at least 192px: %s (%dx%d)"), *Profile.Icon.FilePath, Icon.SizeX, Icon.SizeY));
		}
		else
		{
			Add(ESeverity::Ok, FString::Printf(TEXT("Icon source %s (%dpx)"), *Profile.Icon.FilePath, Icon.SizeX));
		}
	}

	// Signing
	const FString KeyStore = Effective(Profile.KeyStore, AndroidSettings->KeyStore);
	if (KeyStore.IsEmpty())
	{
		Add(ESeverity::Error, TEXT("No signing keystore. Set Key Store in the profile or Distribution Signing in the Android settings"));
	}
	else if (!IFileManager::Get().FileExists(*(FPaths::ProjectDir() / TEXT("Build/Android") / KeyStore)))
	{
		Add(ESeverity::Error, FString::Printf(TEXT("Keystore file not found: Build/Android/%s"), *KeyStore));
	}
	else
	{
		Add(ESeverity::Ok, FString::Printf(TEXT("Keystore Build/Android/%s (alias %s)"), *KeyStore, *Effective(Profile.KeyAlias, AndroidSettings->KeyAlias)));
	}
	if (FONEstoreStoreApplier::HasPasswordsInDefaultEngine())
	{
		Add(ESeverity::Error, TEXT("Config/DefaultEngine.ini contains signing passwords and would be committed. Press Apply Store to move them out (they stay in Config/UserEngine.ini)"));
	}
	if (FONEstoreStoreApplier::HasStoreSigningPasswords(Store))
	{
		Add(ESeverity::Ok, FString::Printf(TEXT("Signing passwords: Config/UserEngine.ini [%s]"), *FONEstoreStoreApplier::SigningSectionName(Store)));
	}
	else
	{
		Add(ESeverity::Error, FString::Printf(TEXT("No signing passwords. Add KeyStorePassword and KeyPassword under [%s] in Config/UserEngine.ini (not committed)"), *FONEstoreStoreApplier::SigningSectionName(Store)));
	}

	if (bONEstore)
	{
		// ONE store settings
		if (Settings->LicenseKey.IsEmpty())
		{
			Add(Settings->bEnableAppLicenseCheck ? ESeverity::Error : ESeverity::Warning, Settings->bEnableAppLicenseCheck
				? TEXT("No License Key. The app license check (ALC) needs it")
				: TEXT("No License Key, so purchase signatures are not verified on the device (verify them on your server)"));
		}
		else
		{
			Add(ESeverity::Ok, TEXT("ONE store license key is set"));
		}
		Add(ESeverity::Ok, Settings->bEnableAppLicenseCheck
			? FString::Printf(TEXT("sdk-iap %s, sdk-licensing %s (App License Check on) - Maven Central"), *Settings->SdkIapVersion, *Settings->SdkLicensingVersion)
			: FString::Printf(TEXT("sdk-iap %s (App License Check off) - Maven Central"), *Settings->SdkIapVersion));

		// Debug and test settings that must not ship
		if (!Settings->DevOption.IsEmpty())
		{
			// A build connected to a test store (onestore:dev_option) must not be uploaded, so this is an error that blocks Release AAB
			Add(ESeverity::Error, FString::Printf(TEXT("Test Store is %s (onestore:dev_option). Set it to None for release builds"), *Settings->DevOption));
		}
		if (Settings->bDebugLog)
		{
			Add(ESeverity::Ok, TEXT("Debug Log is on - it applies to non-shipping builds only"));
		}
		if (Settings->bDisableLocalAcknowledgeAndConsume)
		{
			Add(ESeverity::Warning, TEXT("bDisableLocalAcknowledgeAndConsume is on: the device never consumes or acknowledges purchases, so your server must do it for every purchase"));
		}
		Add(ESeverity::Ok, TEXT("The Google Play plugin (OnlineSubsystemGooglePlay) is left out of ONE store builds made with Build Test APK / Build Release AAB or PackageForStore.ps1"));
	}
	else
	{
		FString Problem;
		if (IsPluginOptionalInProject(Problem))
		{
			Add(ESeverity::Ok, TEXT("The ONE store plugin is left out of Google Play builds (Optional in the .uproject)"));
		}
		else
		{
			Add(ESeverity::Error, Problem);
		}
		FString GooglePlayLicenseKey;
		GConfig->GetString(TEXT("/Script/AndroidRuntimeSettings.AndroidRuntimeSettings"), TEXT("GooglePlayLicenseKey"), GooglePlayLicenseKey, GEngineIni);
		if (GooglePlayLicenseKey.IsEmpty())
		{
			Add(ESeverity::Warning, TEXT("Google Play License Key is empty (Project Settings > Android > Google Play Services)"));
		}
	}

	return Items;
}

bool FONEstoreStoreChecker::HasErrors(const TArray<FONEstoreCheckItem>& Items)
{
	return Items.ContainsByPredicate([](const FONEstoreCheckItem& Item) { return Item.Severity == ESeverity::Error; });
}

void FONEstoreStoreChecker::ReportToMessageLog(EONEstoreAndroidStore Store, const TArray<FONEstoreCheckItem>& Items)
{
	FMessageLog Log(MessageLogName());
	Log.NewPage(FText::Format(LOCTEXT("CheckPage", "{0} Release Check"), FText::FromString(CheckStoreLabel(Store))));
	for (const FONEstoreCheckItem& Item : Items)
	{
		const FText Text = FText::FromString(Item.Text);
		switch (Item.Severity)
		{
		case ESeverity::Error:		Log.Error(Text); break;
		case ESeverity::Warning:	Log.Warning(Text); break;
		default:					Log.Info(Text); break;
		}
	}
	Log.Open(EMessageSeverity::Info, true);
}

#undef LOCTEXT_NAMESPACE

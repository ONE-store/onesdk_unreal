// Copyright One store Co., Ltd.

#include "OneSdkStoreChecker.h"
#include "AndroidRuntimeSettings.h"
#include "Dom/JsonObject.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "ImageCore.h"
#include "Interfaces/IPluginManager.h"
#include "Logging/MessageLog.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OneSdkIosApplier.h"
#include "OneSdkPluginConflict.h"
#include "OneSdkStoreApplier.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

#define LOCTEXT_NAMESPACE "OneSdkStoreChecker"

namespace
{
	using ESeverity = FOneSdkCheckItem::ESeverity;

	FString StoreName(EOneSdkFlavor Flavor)
	{
		switch (Flavor)
		{
		case EOneSdkFlavor::OneStore:	return TEXT("ONE store");
		case EOneSdkFlavor::GooglePlay:	return TEXT("Google Play");
		default:						return TEXT("Both (test)");
		}
	}

	// The profile value if set, otherwise the current Android setting: the value packaging for that store will use
	FString Effective(const FString& ProfileValue, const FString& Current)
	{
		return ProfileValue.IsEmpty() ? Current : ProfileValue;
	}

	bool IsMacEditor()
	{
		return PLATFORM_MAC != 0;
	}

	// Bundle IDs have letters, digits, hyphens and periods only
	bool IsValidBundleId(const FString& BundleId)
	{
		for (const TCHAR Char : BundleId)
		{
			if (!FChar::IsAlnum(Char) && Char != TEXT('-') && Char != TEXT('.'))
			{
				return false;
			}
		}
		return !BundleId.IsEmpty();
	}

	// CFBundleShortVersionString for the App Store: one to three numbers separated by periods
	bool IsValidAppStoreVersion(const FString& Version)
	{
		TArray<FString> Parts;
		Version.ParseIntoArray(Parts, TEXT("."), false);
		if (Parts.Num() < 1 || Parts.Num() > 3)
		{
			return false;
		}
		for (const FString& Part : Parts)
		{
			if (Part.IsEmpty() || !Part.IsNumeric() || Part.Contains(TEXT("-")) || Part.Contains(TEXT("+")))
			{
				return false;
			}
		}
		return true;
	}

	void Report(const FText& Store, const TArray<FOneSdkCheckItem>& Items)
	{
		FMessageLog Log(TEXT("OneSdk"));
		Log.NewPage(FText::Format(LOCTEXT("CheckPage", "{0} Release Check"), Store));
		for (const FOneSdkCheckItem& Item : Items)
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
}

TArray<FOneSdkCheckItem> FOneSdkStoreChecker::Check(EOneSdkFlavor Flavor)
{
	const UOneSdkSettings* OneSdkSettings = GetDefault<UOneSdkSettings>();
	const FOneSdkStoreProfile& Profile = OneSdkSettings->GetStoreProfile(Flavor);
	const UAndroidRuntimeSettings* AndroidSettings = GetDefault<UAndroidRuntimeSettings>();
	const bool bWithOneStore = Flavor != EOneSdkFlavor::GooglePlay;

	TArray<FOneSdkCheckItem> Items;
	auto Add = [&Items](ESeverity Severity, const FString& Text) { Items.Add({ Severity, Text }); };

	// The other ONE store plugin in the same project: the build is refused by the module rules
	if (FOneSdkPluginConflict::IsOtherPluginEnabled())
	{
		Add(ESeverity::Error, FOneSdkPluginConflict::Message().ToString());
	}

	if (Flavor == EOneSdkFlavor::All)
	{
		Add(ESeverity::Warning, TEXT("Both (test) is a test build with both store modules. Upload a ONE store or Google Play build to the stores"));
	}

	// App info
	const FString PackageName = Effective(Profile.PackageName, AndroidSettings->PackageName);
	if (Profile.PackageName.IsEmpty())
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
	const FOneSdkStoreProfile& Other = OneSdkSettings->GetStoreProfile(Flavor == EOneSdkFlavor::GooglePlay ? EOneSdkFlavor::OneStore : EOneSdkFlavor::GooglePlay);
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
	if (FOneSdkStoreApplier::HasStoreSigningPasswords(Flavor))
	{
		Add(ESeverity::Ok, FString::Printf(TEXT("Signing passwords: Config/UserEngine.ini [%s]"), *FOneSdkStoreApplier::SigningSectionName(Flavor)));
	}
	else
	{
		Add(ESeverity::Error, FString::Printf(TEXT("No signing passwords. Add KeyStorePassword and KeyPassword under [%s] in Config/UserEngine.ini (not committed)"), *FOneSdkStoreApplier::SigningSectionName(Flavor)));
	}

	// Store keys
	if (bWithOneStore)
	{
		if (OneSdkSettings->OneStorePublicKey.IsEmpty())
		{
			Add(ESeverity::Error, TEXT("No OneStorePublicKey (ONE store license key). It is required for the license check"));
		}
		else
		{
			Add(ESeverity::Ok, TEXT("ONE store license key is set"));
		}
	}

	// Debug and test settings that must not ship
	if (OneSdkSettings->bDebugLog)
	{
		Add(ESeverity::Warning, TEXT("bDebugLog is on. Turn it off for release builds (purchase tokens and signatures are logged)"));
	}
	if (bWithOneStore && !OneSdkSettings->OneStoreDevOption.IsEmpty())
	{
		// A build connected to a test store (onestore:dev_option) must not be uploaded, so this is an error that blocks Release AAB
		Add(ESeverity::Error, FString::Printf(TEXT("Test Store is %s (onestore:dev_option). Set it to None for release builds"), *OneSdkSettings->OneStoreDevOption));
	}

	// Repository
	Add(ESeverity::Ok, OneSdkSettings->OneSdkMavenUrl.IsEmpty()
		? FString::Printf(TEXT("ONEsdk %s — Maven Central"), *OneSdkSettings->OneSdkVersion)
		: FString::Printf(TEXT("ONEsdk %s — %s"), *OneSdkSettings->OneSdkVersion, *OneSdkSettings->OneSdkMavenUrl));

	return Items;
}

TArray<FOneSdkCheckItem> FOneSdkStoreChecker::CheckIos()
{
	const UOneSdkSettings* OneSdkSettings = GetDefault<UOneSdkSettings>();
	const FOneSdkAppStoreProfile& Profile = OneSdkSettings->AppStoreProfile;
	const FOneSdkIosApplier::FEffective Ios = FOneSdkIosApplier::GetEffective();

	TArray<FOneSdkCheckItem> Items;
	auto Add = [&Items](ESeverity Severity, const FString& Text) { Items.Add({ Severity, Text }); };

	// The other ONE store plugin in the same project: the build is refused by the module rules (iOS builds as well)
	if (FOneSdkPluginConflict::IsOtherPluginEnabled())
	{
		Add(ESeverity::Error, FOneSdkPluginConflict::Message().ToString());
	}

#if !PLATFORM_MAC
	Add(ESeverity::Warning, TEXT("iOS packaging needs a Mac. This check only looks at the settings"));
#endif

	// The profile is written to the project when it is edited in Project Settings and before a build, so a difference means the project was changed somewhere else
	const TArray<FString> Mismatches = FOneSdkIosApplier::FindMismatches();
	if (!Mismatches.IsEmpty())
	{
		Add(ESeverity::Warning, FString::Printf(TEXT("The iOS project settings differ from the iOS store profile: %s. The build uses the profile's values and writes them to the project"), *FString::Join(Mismatches, TEXT(", "))));
	}

	// App info
	if (Ios.BundleId.IsEmpty())
	{
		Add(ESeverity::Error, TEXT("No bundle ID. Set Bundle ID in the iOS store profile"));
	}
	else if (!IsValidBundleId(Ios.BundleId))
	{
		Add(ESeverity::Error, FString::Printf(TEXT("The bundle ID may have only letters, digits, hyphens and periods: %s"), *Ios.BundleId));
	}
	else if (Profile.BundleId.IsEmpty())
	{
		Add(ESeverity::Warning, FString::Printf(TEXT("The profile has no bundle ID, so the project setting (%s) is used"), *Ios.BundleId));
	}
	else
	{
		Add(ESeverity::Ok, FString::Printf(TEXT("Bundle ID %s, app name %s"), *Ios.BundleId, Ios.AppName.IsEmpty() ? TEXT("(project name)") : *Ios.AppName));
	}

	if (!IsValidAppStoreVersion(Ios.Version))
	{
		Add(ESeverity::Error, FString::Printf(TEXT("The version must be one to three numbers separated by periods, such as 1.2.0: %s"), Ios.Version.IsEmpty() ? TEXT("(none)") : *Ios.Version));
	}
	else
	{
		// The counter the engine keeps for the build number. Its file is named after the project folder
		FString ProjectDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir());
		FPaths::NormalizeDirectoryName(ProjectDir);
		const FString CounterFile = ProjectDir / TEXT("Build/IOS") / (FPaths::GetCleanFilename(ProjectDir) + TEXT(".PackageVersionCounter"));
		FString Counter;
		if (IFileManager::Get().FileExists(*CounterFile))
		{
			FFileHelper::LoadFileToString(Counter, *CounterFile);
		}
		FString LastBuild;
		Counter.TrimStartAndEnd().Split(TEXT("."), nullptr, &LastBuild, ESearchCase::CaseSensitive, ESearchDir::FromEnd);
		Add(ESeverity::Ok, FString::Printf(TEXT("Version %s. The build number goes up by one with every packaging%s. The store rejects a version and build number it already has"),
			*Ios.Version, LastBuild.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" (last: %s)"), *LastBuild)));
	}

	// Icon
	if (!Profile.Icon.FilePath.IsEmpty())
	{
		FImage Icon;
		FString Error;
		if (FOneSdkIosApplier::LoadIconSource(Profile, Icon, Error))
		{
			Add(ESeverity::Ok, FString::Printf(TEXT("Icon source %s (%dpx, no transparency)"), *Profile.Icon.FilePath, Icon.SizeX));
		}
		else
		{
			Add(ESeverity::Error, Error);
		}
	}
	else if (IFileManager::Get().FileExists(*(FPaths::ProjectDir() / FOneSdkIosApplier::IconSetDir() / TEXT("Icon1024.png"))))
	{
		Add(ESeverity::Ok, FString::Printf(TEXT("The profile has no icon source, so the icons in %s are used"), *FOneSdkIosApplier::IconSetDir()));
	}
	else
	{
		Add(ESeverity::Warning, TEXT("No app icon: the build gets the engine's default icon. Set Icon in the iOS store profile"));
	}

	// Signing
	if (Ios.TeamId.IsEmpty())
	{
		Add(ESeverity::Error, TEXT("No team ID. Set Team ID in the iOS store profile"));
	}
	else
	{
		if (Profile.TeamId.IsEmpty())
		{
			Add(ESeverity::Warning, FString::Printf(TEXT("The profile has no team ID, so the project's signing settings (team %s) are used"), *Ios.TeamId));
		}
		if (Ios.bAutomaticSigning)
		{
			Add(ESeverity::Ok, FString::Printf(TEXT("Automatic signing, team %s. Xcode needs an account of this team (Xcode > Settings > Accounts), with App Store Connect access to upload"), *Ios.TeamId));
		}
		else
		{
			if (Ios.SigningIdentity.IsEmpty())
			{
				Add(ESeverity::Error, TEXT("Manual signing without a signing identity. Set Signing Identity in the iOS store profile"));
			}
			if (Ios.ProvisioningProfile.IsEmpty())
			{
				Add(ESeverity::Error, TEXT("Manual signing without a provisioning profile. Set Provisioning Profile in the iOS store profile"));
			}
			else if (!Ios.ProvisioningProfile.EndsWith(TEXT(".mobileprovision")))
			{
				// The engine's setting takes a profile name or UUID too, but its build tool then passes Xcode the wrong text
				Add(ESeverity::Error, FString::Printf(TEXT("The provisioning profile must be the path of a .mobileprovision file: %s"), *Ios.ProvisioningProfile));
			}
			// The file is on the Mac that builds, so it is looked for only there
			else if (IsMacEditor() && !IFileManager::Get().FileExists(*FOneSdkIosApplier::ResolveProvisioningProfileFile(Ios.ProvisioningProfile)))
			{
				Add(ESeverity::Error, FString::Printf(TEXT("Provisioning profile file not found: %s"), *FOneSdkIosApplier::ResolveProvisioningProfileFile(Ios.ProvisioningProfile)));
			}
			else if (!Ios.SigningIdentity.IsEmpty())
			{
				Add(ESeverity::Ok, FString::Printf(TEXT("Manual signing, team %s (identity %s, provisioning profile %s). An App Store build needs a distribution certificate and an App Store provisioning profile"),
					*Ios.TeamId, *Ios.SigningIdentity, *Ios.ProvisioningProfile));
			}
		}
	}

	// Debug settings that must not ship
	if (OneSdkSettings->bDebugLog)
	{
		Add(ESeverity::Warning, TEXT("bDebugLog is on. Turn it off for release builds (purchase details are logged)"));
	}

	// ONEsdk for iOS is bundled with the plugin
	const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("OneSdk"));
	const FString BuildInfoFile = Plugin.IsValid() ? Plugin->GetBaseDir() / TEXT("Source/ThirdParty/OneSdkIOS/BUILD_INFO.json") : FString();
	FString BuildInfo;
	if (IFileManager::Get().FileExists(*BuildInfoFile) && FFileHelper::LoadFileToString(BuildInfo, *BuildInfoFile))
	{
		FString Tag;
		TSharedPtr<FJsonObject> Json;
		if (FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(BuildInfo), Json) && Json.IsValid())
		{
			Json->TryGetStringField(TEXT("tag"), Tag);
		}
		Add(ESeverity::Ok, FString::Printf(TEXT("ONEsdk iOS %s (frameworks in the plugin)"), Tag.IsEmpty() ? TEXT("(unknown version)") : *Tag));
	}
	else
	{
		Add(ESeverity::Error, TEXT("The ONEsdk iOS frameworks are missing from the plugin (Source/ThirdParty/OneSdkIOS)"));
	}

	return Items;
}

bool FOneSdkStoreChecker::HasErrors(const TArray<FOneSdkCheckItem>& Items)
{
	return Items.ContainsByPredicate([](const FOneSdkCheckItem& Item) { return Item.Severity == ESeverity::Error; });
}

void FOneSdkStoreChecker::ReportToMessageLog(EOneSdkFlavor Flavor, const TArray<FOneSdkCheckItem>& Items)
{
	Report(FText::FromString(StoreName(Flavor)), Items);
}

void FOneSdkStoreChecker::ReportIosToMessageLog(const TArray<FOneSdkCheckItem>& Items)
{
	Report(LOCTEXT("Ios", "iOS"), Items);
}

#undef LOCTEXT_NAMESPACE

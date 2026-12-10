// Copyright One store Co., Ltd.

#include "OneSdkStoreApplier.h"
#include "AndroidRuntimeSettings.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OneSdkEditorUtils.h"
#include "Runtime/Launch/Resources/Version.h"

// The debug keystore settings (DebugKeyStore, DebugKeyAlias and their passwords) were added to UAndroidRuntimeSettings in UE 5.5.
// On older engines there is no debug key setting: the engine signs non-distribution (Development) builds with
// ~/.android/debug.keystore and uses the release key (KeyStore/KeyAlias) only for distribution builds
#define ONESDK_HAS_ANDROID_DEBUG_KEY (ENGINE_MAJOR_VERSION > 5 || (ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 5))

namespace
{
	/** True when the project uses a separate debug keystore (Development builds also signed with the release key) */
	bool HasDebugKey(const UAndroidRuntimeSettings* AndroidSettings)
	{
#if ONESDK_HAS_ANDROID_DEBUG_KEY
		return AndroidSettings && !AndroidSettings->DebugKeyStore.IsEmpty();
#else
		return false;
#endif
	}

	// Launcher icons under Build/Android/res: folder and size in pixels
	struct FIconSize
	{
		const TCHAR* Folder;
		int32 Size;
	};
	const FIconSize IconSizes[] = {
		{ TEXT("drawable"), 48 },
		{ TEXT("drawable-ldpi"), 36 },
		{ TEXT("drawable-mdpi"), 48 },
		{ TEXT("drawable-hdpi"), 72 },
		{ TEXT("drawable-xhdpi"), 96 },
		{ TEXT("drawable-xxhdpi"), 144 },
		{ TEXT("drawable-xxxhdpi"), 192 },
	};
	constexpr int32 MinIconSize = 192;

	FString FlavorName(EOneSdkFlavor Flavor)
	{
		return StaticEnum<EOneSdkFlavor>()->GetNameStringByValue(static_cast<int64>(Flavor));
	}

	// Writes one property of a settings object to DefaultEngine.ini, leaving other lines and comments alone
	void SaveProperty(UObject* Settings, FName PropertyName)
	{
		const FProperty* Property = Settings->GetClass()->FindPropertyByName(PropertyName);
		check(Property);
		Settings->UpdateSinglePropertyInConfigFile(Property, Settings->GetDefaultConfigFilename());
	}

	FString IniOverrideArg(const TCHAR* Key, const FString& Value)
	{
		return FString::Printf(TEXT("\"-ini:Engine:[/Script/AndroidRuntimeSettings.AndroidRuntimeSettings]:%s=%s\""), Key, *Value);
	}

	const TCHAR* AndroidSection = TEXT("/Script/AndroidRuntimeSettings.AndroidRuntimeSettings");

	// Signing passwords are read from and written to this file only (not committed). Never to DefaultEngine.ini
	FString UserEngineIni()
	{
		return FPaths::ProjectConfigDir() / TEXT("UserEngine.ini");
	}

	FString SigningSection(EOneSdkFlavor Flavor)
	{
		return Flavor == EOneSdkFlavor::GooglePlay ? TEXT("OneSdkSigning.GooglePlay") : TEXT("OneSdkSigning.OneStore");
	}

	// Both passwords in [OneSdkSigning.<Store>]. True only when both are set
	bool ReadStorePasswords(EOneSdkFlavor Flavor, FString& OutStorePassword, FString& OutKeyPassword)
	{
		FConfigFile UserIni;
		UserIni.Read(UserEngineIni());
		const FString Section = SigningSection(Flavor);
		return UserIni.GetString(*Section, TEXT("KeyStorePassword"), OutStorePassword) && !OutStorePassword.IsEmpty()
			&& UserIni.GetString(*Section, TEXT("KeyPassword"), OutKeyPassword) && !OutKeyPassword.IsEmpty();
	}

	/**
	 * Copies the passwords in [OneSdkSigning.<Store>] to the Android settings section of UserEngine.ini (and the Debug ones when a debug key is used).
	 * Each store is assumed to have its own keystore, so the section is always required: fails if it is missing or empty. Password values are never logged
	 */
	bool WritePasswords(EOneSdkFlavor Flavor, bool bDebugKey, UAndroidRuntimeSettings* AndroidSettings, TArray<FString>& OutLog)
	{
		const FString Section = SigningSection(Flavor);
		FString StorePassword;
		FString KeyPassword;
		if (!ReadStorePasswords(Flavor, StorePassword, KeyPassword))
		{
			OutLog.Add(FString::Printf(TEXT("Add KeyStorePassword and KeyPassword under [%s] in Config/UserEngine.ini (Android Store Profiles > Signing Passwords > Open UserEngine.ini)"), *Section));
			return false;
		}

		TArray<TPair<FString, FString>> Values = { { TEXT("KeyStorePassword"), StorePassword }, { TEXT("KeyPassword"), KeyPassword } };
		if (bDebugKey)
		{
			Values.Add({ TEXT("DebugKeyStorePassword"), StorePassword });
			Values.Add({ TEXT("DebugKeyPassword"), KeyPassword });
		}
		if (!FOneSdkEditorUtils::SetIniValues(UserEngineIni(), AndroidSection, Values))
		{
			OutLog.Add(TEXT("Cannot write Config/UserEngine.ini"));
			return false;
		}

		if (AndroidSettings)
		{
			AndroidSettings->KeyStorePassword = StorePassword;
			AndroidSettings->KeyPassword = KeyPassword;
#if ONESDK_HAS_ANDROID_DEBUG_KEY
			if (bDebugKey)
			{
				AndroidSettings->DebugKeyStorePassword = StorePassword;
				AndroidSettings->DebugKeyPassword = KeyPassword;
			}
#endif
		}
		OutLog.Add(FString::Printf(TEXT("Signing passwords = Config/UserEngine.ini [%s]"), *Section));
		return true;
	}
}

bool FOneSdkStoreApplier::Apply(EOneSdkFlavor Flavor, TArray<FString>& OutLog)
{
	UOneSdkSettings* OneSdkSettings = GetMutableDefault<UOneSdkSettings>();
	const FOneSdkStoreProfile& Profile = OneSdkSettings->GetStoreProfile(Flavor);
	UAndroidRuntimeSettings* AndroidSettings = GetMutableDefault<UAndroidRuntimeSettings>();

	if (OneSdkSettings->Flavor != Flavor)
	{
		OneSdkSettings->Flavor = Flavor;
		SaveProperty(OneSdkSettings, GET_MEMBER_NAME_CHECKED(UOneSdkSettings, Flavor));
		OutLog.Add(FString::Printf(TEXT("Flavor = %s"), *FlavorName(Flavor)));
		CleanAndroidBuildCache(OutLog);
	}

	if (!Profile.PackageName.IsEmpty() && AndroidSettings->PackageName != Profile.PackageName)
	{
		AndroidSettings->PackageName = Profile.PackageName;
		SaveProperty(AndroidSettings, GET_MEMBER_NAME_CHECKED(UAndroidRuntimeSettings, PackageName));
		OutLog.Add(FString::Printf(TEXT("Package name = %s"), *Profile.PackageName));
	}

	if (!Profile.AppName.IsEmpty() && AndroidSettings->ApplicationDisplayName != Profile.AppName)
	{
		AndroidSettings->ApplicationDisplayName = Profile.AppName;
		SaveProperty(AndroidSettings, GET_MEMBER_NAME_CHECKED(UAndroidRuntimeSettings, ApplicationDisplayName));
		OutLog.Add(FString::Printf(TEXT("App name = %s"), *Profile.AppName));
	}

	// Projects with a debug keystore (Development builds also signed with the release key) get the Debug fields updated too
	const bool bDebugKey = HasDebugKey(AndroidSettings);
	auto SetSigning = [&](FString& Field, FName PropertyName, const FString& Value)
	{
		if (!Value.IsEmpty() && Field != Value)
		{
			Field = Value;
			SaveProperty(AndroidSettings, PropertyName);
			return true;
		}
		return false;
	};
	bool bKeyChanged = SetSigning(AndroidSettings->KeyStore, GET_MEMBER_NAME_CHECKED(UAndroidRuntimeSettings, KeyStore), Profile.KeyStore);
	bKeyChanged |= SetSigning(AndroidSettings->KeyAlias, GET_MEMBER_NAME_CHECKED(UAndroidRuntimeSettings, KeyAlias), Profile.KeyAlias);
#if ONESDK_HAS_ANDROID_DEBUG_KEY
	if (bDebugKey)
	{
		bKeyChanged |= SetSigning(AndroidSettings->DebugKeyStore, GET_MEMBER_NAME_CHECKED(UAndroidRuntimeSettings, DebugKeyStore), Profile.KeyStore);
		bKeyChanged |= SetSigning(AndroidSettings->DebugKeyAlias, GET_MEMBER_NAME_CHECKED(UAndroidRuntimeSettings, DebugKeyAlias), Profile.KeyAlias);
	}
#endif
	if (bKeyChanged)
	{
		OutLog.Add(FString::Printf(TEXT("Signing key = %s (alias %s)"), *AndroidSettings->KeyStore, *AndroidSettings->KeyAlias));
	}

	if (Profile.VersionCode > 0 && AndroidSettings->StoreVersion != Profile.VersionCode)
	{
		AndroidSettings->StoreVersion = Profile.VersionCode;
		SaveProperty(AndroidSettings, GET_MEMBER_NAME_CHECKED(UAndroidRuntimeSettings, StoreVersion));
		OutLog.Add(FString::Printf(TEXT("Version code = %d"), Profile.VersionCode));
	}
	if (SetSigning(AndroidSettings->VersionDisplayName, GET_MEMBER_NAME_CHECKED(UAndroidRuntimeSettings, VersionDisplayName), Profile.VersionName))
	{
		OutLog.Add(FString::Printf(TEXT("Version name = %s"), *Profile.VersionName));
	}
	if (Profile.TargetSdkVersion > 0 && AndroidSettings->TargetSDKVersion != Profile.TargetSdkVersion)
	{
		AndroidSettings->TargetSDKVersion = Profile.TargetSdkVersion;
		SaveProperty(AndroidSettings, GET_MEMBER_NAME_CHECKED(UAndroidRuntimeSettings, TargetSDKVersion));
		OutLog.Add(FString::Printf(TEXT("targetSdk = %d"), Profile.TargetSdkVersion));
	}

	if (!WritePasswords(Flavor, bDebugKey, AndroidSettings, OutLog))
	{
		return false;
	}

	return WriteIcons(Profile, OutLog);
}

bool FOneSdkStoreApplier::BuildOverrideArgs(EOneSdkFlavor Flavor, FString& OutArgs, TArray<FString>& OutLog)
{
	const FOneSdkStoreProfile& Profile = GetDefault<UOneSdkSettings>()->GetStoreProfile(Flavor);

	TArray<FString> Args;
	if (!Profile.PackageName.IsEmpty())
	{
		Args.Add(IniOverrideArg(TEXT("PackageName"), Profile.PackageName));
		OutLog.Add(FString::Printf(TEXT("Package name = %s"), *Profile.PackageName));
	}
	// App name and version name may contain spaces or non-ASCII text, so they are not passed as arguments (UAT passes them to UBT through cmd and a quoted -Target string).
	// Like the passwords, they go to the Android section of UserEngine.ini: UBT and the cooker read it after DefaultEngine.ini, and the backup restores it after the build
	TArray<TPair<FString, FString>> UserIniValues;
	if (!Profile.AppName.IsEmpty())
	{
		UserIniValues.Add({ TEXT("ApplicationDisplayName"), Profile.AppName });
		OutLog.Add(FString::Printf(TEXT("App name = %s"), *Profile.AppName));
	}

	const bool bDebugKey = HasDebugKey(GetDefault<UAndroidRuntimeSettings>());
	if (!Profile.KeyStore.IsEmpty())
	{
		Args.Add(IniOverrideArg(TEXT("KeyStore"), Profile.KeyStore));
		if (bDebugKey)
		{
			Args.Add(IniOverrideArg(TEXT("DebugKeyStore"), Profile.KeyStore));
		}
	}
	if (!Profile.KeyAlias.IsEmpty())
	{
		Args.Add(IniOverrideArg(TEXT("KeyAlias"), Profile.KeyAlias));
		if (bDebugKey)
		{
			Args.Add(IniOverrideArg(TEXT("DebugKeyAlias"), Profile.KeyAlias));
		}
	}
	if (!Profile.KeyStore.IsEmpty() || !Profile.KeyAlias.IsEmpty())
	{
		OutLog.Add(FString::Printf(TEXT("Signing key = %s (alias %s)"), *Profile.KeyStore, *Profile.KeyAlias));
	}
	if (Profile.VersionCode > 0)
	{
		Args.Add(IniOverrideArg(TEXT("StoreVersion"), FString::FromInt(Profile.VersionCode)));
		OutLog.Add(FString::Printf(TEXT("Version code = %d"), Profile.VersionCode));
	}
	if (!Profile.VersionName.IsEmpty())
	{
		UserIniValues.Add({ TEXT("VersionDisplayName"), Profile.VersionName });
		OutLog.Add(FString::Printf(TEXT("Version name = %s"), *Profile.VersionName));
	}
	if (Profile.TargetSdkVersion > 0)
	{
		Args.Add(IniOverrideArg(TEXT("TargetSDKVersion"), FString::FromInt(Profile.TargetSdkVersion)));
		OutLog.Add(FString::Printf(TEXT("targetSdk = %d"), Profile.TargetSdkVersion));
	}
	OutArgs = FString::Join(Args, TEXT(" "));

	if (!UserIniValues.IsEmpty() && !FOneSdkEditorUtils::SetIniValues(UserEngineIni(), AndroidSection, UserIniValues))
	{
		OutLog.Add(TEXT("Cannot write Config/UserEngine.ini"));
		return false;
	}

	// Passwords are never passed as arguments (UAT logs the command line). They go to UserEngine.ini, which the caller restores after the build
	if (!WritePasswords(Flavor, bDebugKey, nullptr, OutLog))
	{
		return false;
	}

	return WriteIcons(Profile, OutLog);
}

bool FOneSdkStoreApplier::WriteIcons(const FOneSdkStoreProfile& Profile, TArray<FString>& OutLog)
{
	if (Profile.Icon.FilePath.IsEmpty())
	{
		return true;
	}

	const FString SourcePath = FPaths::IsRelative(Profile.Icon.FilePath)
		? FPaths::ConvertRelativePathToFull(FPaths::ProjectDir(), Profile.Icon.FilePath)
		: Profile.Icon.FilePath;

	FImage Source;
	if (!FImageUtils::LoadImage(*SourcePath, Source))
	{
		OutLog.Add(FString::Printf(TEXT("Cannot read the icon: %s"), *SourcePath));
		return false;
	}
	if (Source.SizeX != Source.SizeY || Source.SizeX < MinIconSize)
	{
		OutLog.Add(FString::Printf(TEXT("The icon must be square and at least %dpx: %s (%dx%d)"), MinIconSize, *SourcePath, Source.SizeX, Source.SizeY));
		return false;
	}

	const FString ResDir = FPaths::ProjectDir() / TEXT("Build/Android/res");
	for (const FIconSize& Icon : IconSizes)
	{
		FImage Resized;
		FOneSdkEditorUtils::ResizeIcon(Source, Icon.Size, Resized);

		const FString IconPath = ResDir / Icon.Folder / TEXT("icon.png");
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(IconPath), true);
		if (!FImageUtils::SaveImageByExtension(*IconPath, Resized))
		{
			OutLog.Add(FString::Printf(TEXT("Cannot write the icon: %s"), *IconPath));
			return false;
		}
	}
	OutLog.Add(FString::Printf(TEXT("Icon = %s -> Build/Android/res/drawable*/icon.png"), *Profile.Icon.FilePath));
	return true;
}

TArray<FString> FOneSdkStoreApplier::FindMismatches(EOneSdkFlavor Flavor)
{
	const UOneSdkSettings* OneSdkSettings = GetDefault<UOneSdkSettings>();
	const FOneSdkStoreProfile& Profile = OneSdkSettings->GetStoreProfile(Flavor);
	const UAndroidRuntimeSettings* AndroidSettings = GetDefault<UAndroidRuntimeSettings>();

	// Empty profile fields mean "leave unchanged", so they are not compared
	TArray<FString> Mismatches;
	if (OneSdkSettings->Flavor != Flavor)
	{
		Mismatches.Add(TEXT("Flavor"));
	}
	auto Compare = [&Mismatches](const TCHAR* Name, const FString& Current, const FString& Wanted)
	{
		if (!Wanted.IsEmpty() && Current != Wanted)
		{
			Mismatches.Add(Name);
		}
	};
	Compare(TEXT("package name"), AndroidSettings->PackageName, Profile.PackageName);
	Compare(TEXT("app name"), AndroidSettings->ApplicationDisplayName, Profile.AppName);
	Compare(TEXT("keystore"), AndroidSettings->KeyStore, Profile.KeyStore);
	Compare(TEXT("key alias"), AndroidSettings->KeyAlias, Profile.KeyAlias);
	Compare(TEXT("version name"), AndroidSettings->VersionDisplayName, Profile.VersionName);
	if (Profile.VersionCode > 0 && AndroidSettings->StoreVersion != Profile.VersionCode)
	{
		Mismatches.Add(TEXT("version code"));
	}
	if (Profile.TargetSdkVersion > 0 && AndroidSettings->TargetSDKVersion != Profile.TargetSdkVersion)
	{
		Mismatches.Add(TEXT("targetSdk"));
	}
	return Mismatches;
}

void FOneSdkStoreApplier::CleanAndroidBuildCache(TArray<FString>& OutLog)
{
	const FString ProjectDir = FPaths::ProjectDir();
	TArray<FString> Dirs = {
		ProjectDir / TEXT("Intermediate/Android"),
		ProjectDir / TEXT("Intermediate/Build/Android"),
		ProjectDir / TEXT("Binaries/Android"),
	};
	if (const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("OneSdk")))
	{
		Dirs.Add(Plugin->GetBaseDir() / TEXT("Intermediate/Build/Android"));
	}

	int32 Removed = 0;
	for (const FString& Dir : Dirs)
	{
		if (IFileManager::Get().DirectoryExists(*Dir) && IFileManager::Get().DeleteDirectory(*Dir, false, true))
		{
			++Removed;
		}
	}

	// Packaging also builds the editor target of this machine (Win64, Mac). UBT restores the environment (ONESDK_FLAVOR) saved in a reused makefile, so delete it
	TArray<FString> Makefiles;
	IFileManager::Get().FindFilesRecursive(Makefiles, *(ProjectDir / TEXT("Intermediate/Build") / FPlatformProcess::GetBinariesSubdirectory()), TEXT("Makefile.bin"), true, false);
	const FString EditorTarget = FString(FApp::GetProjectName()) + TEXT("Editor");
	for (const FString& Makefile : Makefiles)
	{
		if (Makefile.Contains(TEXT("/") + EditorTarget + TEXT("/")) && IFileManager::Get().Delete(*Makefile, false, true, true))
		{
			++Removed;
		}
	}

	if (Removed > 0)
	{
		OutLog.Add(TEXT("Cleared the Android build cache of the previous Flavor"));
	}
}

FString FOneSdkStoreApplier::SigningSectionName(EOneSdkFlavor Flavor)
{
	return SigningSection(Flavor);
}

bool FOneSdkStoreApplier::AddMissingSigningSections()
{
	const FString Path = UserEngineIni();
	FString Text;
	FFileHelper::LoadFileToString(Text, *Path);
	if (Text.IsEmpty())
	{
		Text = TEXT("; Signing passwords - do not commit this file (.gitignore Config/User*.ini)\r\n");
	}

	FConfigFile UserIni;
	UserIni.Read(Path);
	bool bChanged = false;
	for (EOneSdkFlavor Flavor : { EOneSdkFlavor::OneStore, EOneSdkFlavor::GooglePlay })
	{
		const FString Section = SigningSection(Flavor);
		if (UserIni.Contains(Section))
		{
			continue;
		}
		if (!Text.EndsWith(TEXT("\n")))
		{
			Text += TEXT("\r\n");
		}
		// Keep a section per store even when both stores use the same keystore
		Text += FString::Printf(TEXT("\r\n; Passwords for the %s build keystore (Key Store in Android Store Profiles)\r\n[%s]\r\nKeyStorePassword=\r\nKeyPassword=\r\n"),
			Flavor == EOneSdkFlavor::GooglePlay ? TEXT("Google Play") : TEXT("ONE store"), *Section);
		bChanged = true;
	}
	return !bChanged || FFileHelper::SaveStringToFile(Text, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}

bool FOneSdkStoreApplier::HasStoreSigningPasswords(EOneSdkFlavor Flavor)
{
	FString StorePassword;
	FString KeyPassword;
	return ReadStorePasswords(Flavor, StorePassword, KeyPassword);
}

// Backups live in Intermediate (not committed) because UserEngine.ini contains passwords
static FString BackupDir()
{
	return FPaths::ProjectIntermediateDir() / TEXT("OneSdkStoreBackup");
}

// Files to back up, relative to the project
static TArray<FString> BackupFiles()
{
	TArray<FString> Files = { TEXT("Config/UserEngine.ini") };
	for (const FIconSize& Icon : IconSizes)
	{
		Files.Add(FString(TEXT("Build/Android/res")) / Icon.Folder / TEXT("icon.png"));
	}
	return Files;
}

void FOneSdkStoreApplier::BackupLocalFiles()
{
	IFileManager::Get().DeleteDirectory(*BackupDir(), false, true);
	for (const FString& File : BackupFiles())
	{
		const FString Source = FPaths::ProjectDir() / File;
		if (IFileManager::Get().FileExists(*Source))
		{
			IFileManager::Get().Copy(*(BackupDir() / File), *Source);
		}
	}
	// Marks a complete backup. Files that did not exist (not in the backup) are deleted on restore
	FFileHelper::SaveStringToFile(TEXT("ok"), *(BackupDir() / TEXT("complete")));
}

void FOneSdkStoreApplier::RestoreLocalFiles()
{
	if (!IFileManager::Get().FileExists(*(BackupDir() / TEXT("complete"))))
	{
		return;
	}
	for (const FString& File : BackupFiles())
	{
		const FString Backup = BackupDir() / File;
		const FString Target = FPaths::ProjectDir() / File;
		if (IFileManager::Get().FileExists(*Backup))
		{
			IFileManager::Get().Copy(*Target, *Backup);
		}
		else
		{
			IFileManager::Get().Delete(*Target, false, true, true);
		}
	}
	IFileManager::Get().DeleteDirectory(*BackupDir(), false, true);
}

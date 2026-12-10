// Copyright One store Co., Ltd.

#include "ONEstoreStoreApplier.h"
#include "ONEstoreRuntimeSettings.h"
#include "AndroidRuntimeSettings.h"
#include "HAL/FileManager.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Runtime/Launch/Resources/Version.h"

// The debug keystore settings (DebugKeyStore, DebugKeyAlias and their passwords) were added to UAndroidRuntimeSettings in UE 5.5.
// Older engines sign non-distribution builds with ~/.android/debug.keystore and use KeyStore/KeyAlias only for distribution builds
#define ONESTORE_HAS_ANDROID_DEBUG_KEY (ENGINE_MAJOR_VERSION > 5 || (ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 5))

// FImageCore::ResizeImageAllocDest (filtered resize) was added in UE 5.4. Older engines fall back to the bilinear FImage::ResizeTo
#define ONESTORE_HAS_RESIZE_IMAGE_ALLOC_DEST (ENGINE_MAJOR_VERSION > 5 || (ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 4))

namespace
{
	const TCHAR* const AndroidSection = TEXT("/Script/AndroidRuntimeSettings.AndroidRuntimeSettings");

	/** True when the project uses a separate debug keystore (then Development builds get the store key too) */
	bool HasDebugKey(const UAndroidRuntimeSettings* AndroidSettings)
	{
#if ONESTORE_HAS_ANDROID_DEBUG_KEY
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

	// Writes one property of a settings object to DefaultEngine.ini, leaving other lines and comments alone
	void SaveProperty(UObject* Settings, FName PropertyName)
	{
		const FProperty* Property = Settings->GetClass()->FindPropertyByName(PropertyName);
		check(Property);
		Settings->UpdateSinglePropertyInConfigFile(Property, Settings->GetDefaultConfigFilename());
	}

	FString IniOverrideArg(const TCHAR* Key, const FString& Value)
	{
		return FString::Printf(TEXT("-ini:Engine:[%s]:%s=%s"), AndroidSection, Key, *Value);
	}

	// Signing passwords are read from and written to this file only (not committed). Never to DefaultEngine.ini
	FString UserEngineIni()
	{
		return FPaths::ProjectConfigDir() / TEXT("UserEngine.ini");
	}

	FString SigningSection(EONEstoreAndroidStore Store)
	{
		return Store == EONEstoreAndroidStore::GooglePlay ? TEXT("ONEstoreSigning.GooglePlay") : TEXT("ONEstoreSigning.ONEstore");
	}

	// Both passwords in [ONEstoreSigning.<Store>]. True only when both are set
	bool ReadStorePasswords(EONEstoreAndroidStore Store, FString& OutStorePassword, FString& OutKeyPassword)
	{
		FConfigFile UserIni;
		UserIni.Read(UserEngineIni());
		const FString Section = SigningSection(Store);
		return UserIni.GetString(*Section, TEXT("KeyStorePassword"), OutStorePassword) && !OutStorePassword.IsEmpty()
			&& UserIni.GetString(*Section, TEXT("KeyPassword"), OutKeyPassword) && !OutKeyPassword.IsEmpty();
	}

	// Sets or adds keys in one section of an ini file, leaving other lines and comments alone
	bool SetIniValues(const FString& Path, const FString& Section, const TArray<TPair<FString, FString>>& Values)
	{
		TArray<FString> Lines;
		FFileHelper::LoadFileToStringArray(Lines, *Path);

		const FString Header = FString::Printf(TEXT("[%s]"), *Section);
		int32 SectionStart = Lines.IndexOfByPredicate([&Header](const FString& Line) { return Line.TrimStartAndEnd() == Header; });
		if (SectionStart == INDEX_NONE)
		{
			if (Lines.Num() > 0 && !Lines.Last().TrimStartAndEnd().IsEmpty())
			{
				Lines.Add(FString());
			}
			SectionStart = Lines.Add(Header);
		}
		int32 SectionEnd = SectionStart + 1;
		while (SectionEnd < Lines.Num() && !Lines[SectionEnd].TrimStart().StartsWith(TEXT("[")))
		{
			++SectionEnd;
		}
		int32 InsertAt = SectionEnd;
		while (InsertAt > SectionStart + 1 && Lines[InsertAt - 1].TrimStartAndEnd().IsEmpty())
		{
			--InsertAt;
		}

		for (const TPair<FString, FString>& Value : Values)
		{
			// Quote values the parser would cut or change (// comments, leading or trailing spaces, quotes, braces, a trailing \)
			const FString& Raw = Value.Value;
			const bool bQuote = Raw.Contains(TEXT("//")) || Raw.StartsWith(TEXT(" ")) || Raw.EndsWith(TEXT(" ")) || Raw.StartsWith(TEXT("\""))
				|| Raw.EndsWith(TEXT("\\")) || Raw.Contains(TEXT("{")) || Raw.Contains(TEXT("}"));
			const FString Text = bQuote
				? FString::Printf(TEXT("%s=\"%s\""), *Value.Key, *Value.Value.ReplaceCharWithEscapedChar())
				: FString::Printf(TEXT("%s=%s"), *Value.Key, *Value.Value);
			const FString Prefix = Value.Key + TEXT("=");
			bool bReplaced = false;
			for (int32 Index = SectionStart + 1; Index < InsertAt; ++Index)
			{
				if (Lines[Index].TrimStart().StartsWith(Prefix))
				{
					Lines[Index] = Text;
					bReplaced = true;
				}
			}
			if (!bReplaced)
			{
				Lines.Insert(Text, InsertAt++);
			}
		}
		return FFileHelper::SaveStringToFile(FString::Join(Lines, TEXT("\r\n")) + TEXT("\r\n"), *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	}

	/**
	 * Copies the passwords in [ONEstoreSigning.<Store>] to the Android settings section of UserEngine.ini (and the Debug ones when a debug key
	 * is used). The section is always required, even when both stores share a keystore. Password values are never logged
	 */
	bool WritePasswords(EONEstoreAndroidStore Store, bool bDebugKey, UAndroidRuntimeSettings* AndroidSettings, TArray<FString>& OutLog)
	{
		const FString Section = SigningSection(Store);
		FString StorePassword;
		FString KeyPassword;
		if (!ReadStorePasswords(Store, StorePassword, KeyPassword))
		{
			OutLog.Add(FString::Printf(TEXT("Add KeyStorePassword and KeyPassword under [%s] in Config/UserEngine.ini (Store Profiles > Signing Passwords > Open UserEngine.ini)"), *Section));
			return false;
		}

		TArray<TPair<FString, FString>> Values = { { TEXT("KeyStorePassword"), StorePassword }, { TEXT("KeyPassword"), KeyPassword } };
		if (bDebugKey)
		{
			Values.Add({ TEXT("DebugKeyStorePassword"), StorePassword });
			Values.Add({ TEXT("DebugKeyPassword"), KeyPassword });
		}
		if (!SetIniValues(UserEngineIni(), AndroidSection, Values))
		{
			OutLog.Add(TEXT("Cannot write Config/UserEngine.ini"));
			return false;
		}

		// The passwords are deliberately not put into the in-memory UAndroidRuntimeSettings: anything that later saves that object as a
		// whole (TryUpdateDefaultConfigFile) would write them into DefaultEngine.ini, which is committed. UBT/UAT read UserEngine.ini
		(void)AndroidSettings;
		OutLog.Add(FString::Printf(TEXT("Signing passwords = Config/UserEngine.ini [%s]"), *Section));
		return true;
	}

	const TCHAR* const PasswordKeys[] = { TEXT("KeyStorePassword"), TEXT("KeyPassword"), TEXT("DebugKeyStorePassword"), TEXT("DebugKeyPassword") };

	/** Names of the signing password keys that have a value in the Android section of DefaultEngine.ini (a committed file) */
	TArray<FString> FindPasswordsInDefaultEngine()
	{
		FConfigFile DefaultIni;
		DefaultIni.Read(FPaths::ProjectConfigDir() / TEXT("DefaultEngine.ini"));
		TArray<FString> Found;
		for (const TCHAR* Key : PasswordKeys)
		{
			FString Value;
			if (DefaultIni.GetString(AndroidSection, Key, Value) && !Value.IsEmpty())
			{
				Found.Add(Key);
			}
		}
		return Found;
	}

	// Backups live in Intermediate (not committed) because UserEngine.ini contains passwords
	FString BackupDir()
	{
		return FPaths::ProjectIntermediateDir() / TEXT("ONEstoreStoreBackup");
	}

	// Files to back up, relative to the project
	TArray<FString> BackupFiles()
	{
		TArray<FString> Files = { TEXT("Config/UserEngine.ini") };
		for (const FIconSize& Icon : IconSizes)
		{
			Files.Add(FString(TEXT("Build/Android/res")) / Icon.Folder / TEXT("icon.png"));
		}
		return Files;
	}
}

const FONEstoreStoreProfile& FONEstoreStoreApplier::GetProfile(EONEstoreAndroidStore Store)
{
	const UONEstoreRuntimeSettings* Settings = GetDefault<UONEstoreRuntimeSettings>();
	return Store == EONEstoreAndroidStore::GooglePlay ? Settings->GooglePlayProfile : Settings->ONEstoreProfile;
}

bool FONEstoreStoreApplier::Apply(EONEstoreAndroidStore Store, TArray<FString>& OutLog)
{
	const bool bStoreChanged = FONEstoreAndroidStoreSwitcher::DetectCurrentStore() != Store;
	const FONEstoreStoreSwitchReport Report = FONEstoreAndroidStoreSwitcher::SwitchTo(Store);
	if (!Report.bSucceeded)
	{
		OutLog.Add(Report.Error);
		return false;
	}
	if (bStoreChanged)
	{
		OutLog.Add(FString::Printf(TEXT("Android build -> %s"), FONEstoreAndroidStoreSwitcher::StoreName(Store)));
	}
	for (const FString& Change : Report.Changes)
	{
		// The ini rewrite is logged on every apply; keep the notification to the flags that actually changed
		if (!Change.StartsWith(TEXT("Config/Android/")))
		{
			OutLog.Add(Change);
		}
	}

	const FONEstoreStoreProfile& Profile = GetProfile(Store);
	UAndroidRuntimeSettings* AndroidSettings = GetMutableDefault<UAndroidRuntimeSettings>();

	auto SetString = [AndroidSettings](FString& Field, FName PropertyName, const FString& Value)
	{
		if (!Value.IsEmpty() && Field != Value)
		{
			Field = Value;
			SaveProperty(AndroidSettings, PropertyName);
			return true;
		}
		return false;
	};

	if (SetString(AndroidSettings->PackageName, GET_MEMBER_NAME_CHECKED(UAndroidRuntimeSettings, PackageName), Profile.PackageName))
	{
		OutLog.Add(FString::Printf(TEXT("Package name = %s"), *Profile.PackageName));
	}
	if (SetString(AndroidSettings->ApplicationDisplayName, GET_MEMBER_NAME_CHECKED(UAndroidRuntimeSettings, ApplicationDisplayName), Profile.AppName))
	{
		OutLog.Add(FString::Printf(TEXT("App name = %s"), *Profile.AppName));
	}

	// Projects with a debug keystore (Development builds also signed with the store key) get the Debug fields updated too
	const bool bDebugKey = HasDebugKey(AndroidSettings);
	bool bKeyChanged = SetString(AndroidSettings->KeyStore, GET_MEMBER_NAME_CHECKED(UAndroidRuntimeSettings, KeyStore), Profile.KeyStore);
	bKeyChanged |= SetString(AndroidSettings->KeyAlias, GET_MEMBER_NAME_CHECKED(UAndroidRuntimeSettings, KeyAlias), Profile.KeyAlias);
#if ONESTORE_HAS_ANDROID_DEBUG_KEY
	if (bDebugKey)
	{
		bKeyChanged |= SetString(AndroidSettings->DebugKeyStore, GET_MEMBER_NAME_CHECKED(UAndroidRuntimeSettings, DebugKeyStore), Profile.KeyStore);
		bKeyChanged |= SetString(AndroidSettings->DebugKeyAlias, GET_MEMBER_NAME_CHECKED(UAndroidRuntimeSettings, DebugKeyAlias), Profile.KeyAlias);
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
	if (SetString(AndroidSettings->VersionDisplayName, GET_MEMBER_NAME_CHECKED(UAndroidRuntimeSettings, VersionDisplayName), Profile.VersionName))
	{
		OutLog.Add(FString::Printf(TEXT("Version name = %s"), *Profile.VersionName));
	}
	if (Profile.TargetSdkVersion > 0 && AndroidSettings->TargetSDKVersion != Profile.TargetSdkVersion)
	{
		AndroidSettings->TargetSDKVersion = Profile.TargetSdkVersion;
		SaveProperty(AndroidSettings, GET_MEMBER_NAME_CHECKED(UAndroidRuntimeSettings, TargetSDKVersion));
		OutLog.Add(FString::Printf(TEXT("targetSdk = %d"), Profile.TargetSdkVersion));
	}

	if (!WritePasswords(Store, bDebugKey, AndroidSettings, OutLog))
	{
		return false;
	}
	ClearPasswordsInDefaultEngine(OutLog);
	return WriteIcons(Profile, OutLog);
}

bool FONEstoreStoreApplier::HasPasswordsInDefaultEngine()
{
	return FindPasswordsInDefaultEngine().Num() > 0;
}

void FONEstoreStoreApplier::ClearPasswordsInDefaultEngine(TArray<FString>& OutLog)
{
	const TArray<FString> Found = FindPasswordsInDefaultEngine();
	if (Found.IsEmpty())
	{
		return;
	}
	// Signing passwords belong in UserEngine.ini only (an earlier Apply Store could leave them here); empty them, values never logged
	TArray<TPair<FString, FString>> Empty;
	for (const FString& Key : Found)
	{
		Empty.Add({ Key, FString() });
	}
	if (SetIniValues(FPaths::ProjectConfigDir() / TEXT("DefaultEngine.ini"), AndroidSection, Empty))
	{
		UAndroidRuntimeSettings* AndroidSettings = GetMutableDefault<UAndroidRuntimeSettings>();
		AndroidSettings->KeyStorePassword.Empty();
		AndroidSettings->KeyPassword.Empty();
#if ONESTORE_HAS_ANDROID_DEBUG_KEY
		AndroidSettings->DebugKeyStorePassword.Empty();
		AndroidSettings->DebugKeyPassword.Empty();
#endif
		OutLog.Add(FString::Printf(TEXT("Removed signing passwords from Config/DefaultEngine.ini (%s) - they stay in Config/UserEngine.ini"), *FString::Join(Found, TEXT(", "))));
	}
	else
	{
		OutLog.Add(TEXT("Cannot write Config/DefaultEngine.ini to remove the signing passwords from it"));
	}
}

bool FONEstoreStoreApplier::BuildOverrideArgs(EONEstoreAndroidStore Store, TArray<FString>& OutArgs, TArray<FString>& OutLog)
{
	const FONEstoreStoreProfile& Profile = GetProfile(Store);

	if (!Profile.PackageName.IsEmpty())
	{
		OutArgs.Add(IniOverrideArg(TEXT("PackageName"), Profile.PackageName));
		OutLog.Add(FString::Printf(TEXT("Package name = %s"), *Profile.PackageName));
	}
	// App name and version name may contain spaces or non-ASCII text, so they go to the Android section of UserEngine.ini like the
	// passwords: UBT and the cooker read it after DefaultEngine.ini, and the backup restores it after the build
	TArray<TPair<FString, FString>> UserIniValues;
	if (!Profile.AppName.IsEmpty())
	{
		UserIniValues.Add({ TEXT("ApplicationDisplayName"), Profile.AppName });
		OutLog.Add(FString::Printf(TEXT("App name = %s"), *Profile.AppName));
	}

	const bool bDebugKey = HasDebugKey(GetDefault<UAndroidRuntimeSettings>());
	if (!Profile.KeyStore.IsEmpty())
	{
		OutArgs.Add(IniOverrideArg(TEXT("KeyStore"), Profile.KeyStore));
		if (bDebugKey)
		{
			OutArgs.Add(IniOverrideArg(TEXT("DebugKeyStore"), Profile.KeyStore));
		}
	}
	if (!Profile.KeyAlias.IsEmpty())
	{
		OutArgs.Add(IniOverrideArg(TEXT("KeyAlias"), Profile.KeyAlias));
		if (bDebugKey)
		{
			OutArgs.Add(IniOverrideArg(TEXT("DebugKeyAlias"), Profile.KeyAlias));
		}
	}
	if (!Profile.KeyStore.IsEmpty() || !Profile.KeyAlias.IsEmpty())
	{
		OutLog.Add(FString::Printf(TEXT("Signing key = %s (alias %s)"), *Profile.KeyStore, *Profile.KeyAlias));
	}
	if (Profile.VersionCode > 0)
	{
		OutArgs.Add(IniOverrideArg(TEXT("StoreVersion"), FString::FromInt(Profile.VersionCode)));
		OutLog.Add(FString::Printf(TEXT("Version code = %d"), Profile.VersionCode));
	}
	if (!Profile.VersionName.IsEmpty())
	{
		UserIniValues.Add({ TEXT("VersionDisplayName"), Profile.VersionName });
		OutLog.Add(FString::Printf(TEXT("Version name = %s"), *Profile.VersionName));
	}
	if (Profile.TargetSdkVersion > 0)
	{
		OutArgs.Add(IniOverrideArg(TEXT("TargetSDKVersion"), FString::FromInt(Profile.TargetSdkVersion)));
		OutLog.Add(FString::Printf(TEXT("targetSdk = %d"), Profile.TargetSdkVersion));
	}

	if (!UserIniValues.IsEmpty() && !SetIniValues(UserEngineIni(), AndroidSection, UserIniValues))
	{
		OutLog.Add(TEXT("Cannot write Config/UserEngine.ini"));
		return false;
	}

	// Passwords are never passed as arguments (UAT logs the command line). They go to UserEngine.ini, which the caller restores after the build
	if (!WritePasswords(Store, bDebugKey, nullptr, OutLog))
	{
		return false;
	}
	return WriteIcons(Profile, OutLog);
}

bool FONEstoreStoreApplier::WriteIcons(const FONEstoreStoreProfile& Profile, TArray<FString>& OutLog)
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
#if ONESTORE_HAS_RESIZE_IMAGE_ALLOC_DEST
		FImageCore::ResizeImageAllocDest(Source, Resized, Icon.Size, Icon.Size, ERawImageFormat::BGRA8, EGammaSpace::sRGB);
#else
		Source.ResizeTo(Resized, Icon.Size, Icon.Size, ERawImageFormat::BGRA8, EGammaSpace::sRGB);
#endif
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

TArray<FString> FONEstoreStoreApplier::FindMismatches(EONEstoreAndroidStore Store)
{
	const FONEstoreStoreProfile& Profile = GetProfile(Store);
	const UAndroidRuntimeSettings* AndroidSettings = GetDefault<UAndroidRuntimeSettings>();

	// Empty profile fields mean "leave unchanged", so they are not compared
	TArray<FString> Mismatches;
	if (FONEstoreAndroidStoreSwitcher::DetectCurrentStore() != Store)
	{
		Mismatches.Add(TEXT("store"));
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

FString FONEstoreStoreApplier::SigningSectionName(EONEstoreAndroidStore Store)
{
	return SigningSection(Store);
}

bool FONEstoreStoreApplier::HasStoreSigningPasswords(EONEstoreAndroidStore Store)
{
	FString StorePassword;
	FString KeyPassword;
	return ReadStorePasswords(Store, StorePassword, KeyPassword);
}

bool FONEstoreStoreApplier::AddMissingSigningSections()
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
	for (EONEstoreAndroidStore Store : { EONEstoreAndroidStore::ONEstore, EONEstoreAndroidStore::GooglePlay })
	{
		const FString Section = SigningSection(Store);
		if (UserIni.Contains(Section))
		{
			continue;
		}
		if (!Text.EndsWith(TEXT("\n")))
		{
			Text += TEXT("\r\n");
		}
		// One section per store even when both stores use the same keystore
		Text += FString::Printf(TEXT("\r\n; Passwords for the %s build keystore (Key Store in Store Profiles)\r\n[%s]\r\nKeyStorePassword=\r\nKeyPassword=\r\n"),
			Store == EONEstoreAndroidStore::GooglePlay ? TEXT("Google Play") : TEXT("ONE store"), *Section);
		bChanged = true;
	}
	return !bChanged || FFileHelper::SaveStringToFile(Text, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}

void FONEstoreStoreApplier::BackupLocalFiles()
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

void FONEstoreStoreApplier::RestoreLocalFiles()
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

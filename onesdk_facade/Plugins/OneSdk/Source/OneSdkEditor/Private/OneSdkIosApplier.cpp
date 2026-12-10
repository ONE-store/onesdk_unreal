// Copyright One store Co., Ltd.

#include "OneSdkIosApplier.h"
#include "HAL/FileManager.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Misc/Compression.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Crc.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "OneSdkEditorUtils.h"
#include "UObject/Class.h"
#include "UObject/UObjectGlobals.h"

namespace
{
	const TCHAR* IosSection = TEXT("/Script/IOSRuntimeSettings.IOSRuntimeSettings");
	// UXcodeProjectSettings keeps the section name of the module it used to be in
	const TCHAR* XcodeSection = TEXT("/Script/MacTargetPlatform.XcodeProjectSettings");

	// Files of the app icon set. The engine's own icon set (Engine/Build/IOS/Resources/Assets.xcassets) has the same names and sizes
	struct FIconFile
	{
		const TCHAR* Name;
		int32 Size;
	};
	const FIconFile IconFiles[] = {
		{ TEXT("IPhoneIcon60@2x.png"), 120 },
		{ TEXT("IPadIcon76@2x.png"), 152 },
		{ TEXT("IPadIcon83.5@2x.png"), 167 },
		{ TEXT("Icon1024.png"), 1024 },
	};
	constexpr int32 MinIosIconSize = 1024;

	// Same text as the engine's icon set
	const TCHAR* IconSetContents =
		TEXT("{\n")
		TEXT("  \"images\" : [\n")
		TEXT("    {\n")
		TEXT("      \"size\" : \"60x60\",\n")
		TEXT("      \"idiom\" : \"iphone\",\n")
		TEXT("      \"filename\" : \"IPhoneIcon60@2x.png\",\n")
		TEXT("      \"scale\" : \"2x\"\n")
		TEXT("    },\n")
		TEXT("    {\n")
		TEXT("      \"size\" : \"76x76\",\n")
		TEXT("      \"idiom\" : \"ipad\",\n")
		TEXT("      \"filename\" : \"IPadIcon76@2x.png\",\n")
		TEXT("      \"scale\" : \"2x\"\n")
		TEXT("    },\n")
		TEXT("    {\n")
		TEXT("      \"size\" : \"83.5x83.5\",\n")
		TEXT("      \"idiom\" : \"ipad\",\n")
		TEXT("      \"filename\" : \"IPadIcon83.5@2x.png\",\n")
		TEXT("      \"scale\" : \"2x\"\n")
		TEXT("    },\n")
		TEXT("    {\n")
		TEXT("      \"size\" : \"1024x1024\",\n")
		TEXT("      \"idiom\" : \"ios-marketing\",\n")
		TEXT("      \"filename\" : \"Icon1024.png\",\n")
		TEXT("      \"scale\" : \"1x\"\n")
		TEXT("    }\n")
		TEXT("  ],\n")
		TEXT("  \"info\" : {\n")
		TEXT("    \"version\" : 1,\n")
		TEXT("    \"author\" : \"xcode\"\n")
		TEXT("  }\n")
		TEXT("}");
	const TCHAR* CatalogContents =
		TEXT("{\n")
		TEXT("  \"info\" : {\n")
		TEXT("    \"version\" : 1,\n")
		TEXT("    \"author\" : \"xcode\"\n")
		TEXT("  }\n")
		TEXT("}");

	// The editor's engine ini: DefaultEngine.ini of the project with the engine's defaults under it
	FString ReadIni(const TCHAR* Section, const TCHAR* Key)
	{
		FString Value;
		GConfig->GetString(Section, Key, Value, GEngineIni);
		return Value;
	}

	bool ReadIniBool(const TCHAR* Section, const TCHAR* Key)
	{
		bool bValue = false;
		GConfig->GetBool(Section, Key, bValue, GEngineIni);
		return bValue;
	}

	// IOSProvisioningProfile is a file path setting, saved as (FilePath="..."). Returns the path (or profile name) in it
	FString ReadProvisioningProfile()
	{
		const FString Raw = ReadIni(XcodeSection, TEXT("IOSProvisioningProfile"));
		if (Raw.StartsWith(TEXT("(")))
		{
			FString Path;
			FParse::Value(*Raw, TEXT("FilePath="), Path);
			return Path;
		}
		return Raw;
	}

	bool IsProvisionFile(const FString& Value)
	{
		return Value.EndsWith(TEXT(".mobileprovision"));
	}

	// The profile's value as the engine reads it. The build tool looks for a relative path in Engine/Binaries/Mac and for /Game/<path>
	// in the project folder, so a path in the project folder becomes /Game/<path>. Absolute paths stay
	FString ToEngineProvisioningProfile(const FString& ProfileValue)
	{
		if (!IsProvisionFile(ProfileValue) || !FPaths::IsRelative(ProfileValue))
		{
			return ProfileValue;
		}
		return TEXT("/Game/") + ProfileValue.Replace(TEXT("\\"), TEXT("/"));
	}

	// Text of the ini value: the engine's setting is a file path, saved as (FilePath="...")
	FString ProvisioningProfileIniValue(const FString& EngineValue)
	{
		return FString::Printf(TEXT("(FilePath=\"%s\")"), *EngineValue);
	}

	// DefaultEngine.ini was edited as text, so make the editor read it again: the config cache first, then the engine's settings objects
	// when their modules are loaded, so the iOS and Xcode pages of Project Settings show the new values
	void ReloadEngineIni()
	{
		FString Unused;
		FConfigCacheIni::LoadGlobalIniFile(Unused, TEXT("Engine"), nullptr, true);
		for (const TCHAR* ClassPath : { TEXT("/Script/IOSRuntimeSettings.IOSRuntimeSettings"), TEXT("/Script/MacTargetPlatformSettings.XcodeProjectSettings") })
		{
			if (UClass* Class = FindObject<UClass>(nullptr, ClassPath))
			{
				Class->GetDefaultObject()->ReloadConfig();
			}
		}
	}

	void AppendBigEndian(TArray<uint8>& Out, uint32 Value)
	{
		Out.Add(static_cast<uint8>(Value >> 24));
		Out.Add(static_cast<uint8>(Value >> 16));
		Out.Add(static_cast<uint8>(Value >> 8));
		Out.Add(static_cast<uint8>(Value));
	}

	// PNG chunk: length, type, data, CRC-32 of type and data
	void AppendChunk(TArray<uint8>& Out, const ANSICHAR* Type, const uint8* Data, int32 Size)
	{
		AppendBigEndian(Out, static_cast<uint32>(Size));
		const int32 Start = Out.Num();
		Out.Append(reinterpret_cast<const uint8*>(Type), 4);
		Out.Append(Data, Size);
		AppendBigEndian(Out, FCrc::MemCrc32(Out.GetData() + Start, Size + 4));
	}

	/**
	 * Encodes a BGRA8 image as an 8-bit RGB PNG. App Store icons must not have an alpha channel, and the engine's PNG writer
	 * always writes one (RGBA), so the icon files are written here
	 */
	bool EncodeRgbPng(const FImage& Image, TArray<uint8>& OutPng)
	{
		const int32 Width = Image.SizeX;
		const int32 Height = Image.SizeY;
		const TArrayView64<const FColor> Pixels = Image.AsBGRA8();

		// Each row: filter type 2 (Up - every byte minus the byte above it, which compresses better than the plain bytes), then R G B per pixel
		const int32 RowBytes = Width * 3;
		TArray<uint8> Rows;
		Rows.SetNumUninitialized(Height * (1 + RowBytes));
		TArray<uint8> Line;
		Line.SetNumUninitialized(RowBytes);
		TArray<uint8> Above;
		Above.SetNumZeroed(RowBytes);
		uint8* Dest = Rows.GetData();
		for (int32 Y = 0; Y < Height; ++Y)
		{
			for (int32 X = 0; X < Width; ++X)
			{
				const FColor& Pixel = Pixels[static_cast<int64>(Y) * Width + X];
				Line[X * 3] = Pixel.R;
				Line[X * 3 + 1] = Pixel.G;
				Line[X * 3 + 2] = Pixel.B;
			}
			*Dest++ = 2;
			for (int32 Index = 0; Index < RowBytes; ++Index)
			{
				*Dest++ = static_cast<uint8>(Line[Index] - Above[Index]);
			}
			Swap(Line, Above);
		}

		int32 CompressedSize = FCompression::CompressMemoryBound(NAME_Zlib, Rows.Num());
		TArray<uint8> Compressed;
		Compressed.SetNumUninitialized(CompressedSize);
		if (!FCompression::CompressMemory(NAME_Zlib, Compressed.GetData(), CompressedSize, Rows.GetData(), Rows.Num()))
		{
			return false;
		}

		static const uint8 Signature[] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
		OutPng.Reset();
		OutPng.Append(Signature, UE_ARRAY_COUNT(Signature));

		TArray<uint8> Header;
		AppendBigEndian(Header, static_cast<uint32>(Width));
		AppendBigEndian(Header, static_cast<uint32>(Height));
		Header.Add(8);	// bit depth
		Header.Add(2);	// color type: RGB
		Header.Add(0);	// compression: deflate
		Header.Add(0);	// filter method
		Header.Add(0);	// not interlaced
		AppendChunk(OutPng, "IHDR", Header.GetData(), Header.Num());
		AppendChunk(OutPng, "IDAT", Compressed.GetData(), CompressedSize);
		AppendChunk(OutPng, "IEND", nullptr, 0);
		return true;
	}

	// Writes a text file only when there is none yet
	bool WriteTextIfMissing(const FString& Path, const TCHAR* Text)
	{
		return IFileManager::Get().FileExists(*Path)
			|| FFileHelper::SaveStringToFile(Text, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	}
}

FString FOneSdkIosApplier::IconSetDir()
{
	return TEXT("Build/IOS/Resources/Assets.xcassets/AppIcon.appiconset");
}

FOneSdkIosApplier::FEffective FOneSdkIosApplier::GetEffective()
{
	const FOneSdkAppStoreProfile& Profile = GetDefault<UOneSdkSettings>()->AppStoreProfile;
	auto Pick = [](const FString& ProfileValue, const FString& Current) { return ProfileValue.IsEmpty() ? Current : ProfileValue; };

	// Xcode builds take the bundle ID and signing from the Xcode project settings, so those are the current values
	FEffective Result;
	Result.BundleId = Pick(Profile.BundleId, ReadIni(XcodeSection, TEXT("BundleIdentifier")));
	Result.AppName = Pick(Profile.AppName, ReadIni(IosSection, TEXT("BundleDisplayName")));
	Result.Version = Pick(Profile.Version, ReadIni(IosSection, TEXT("VersionInfo")));
	if (Profile.TeamId.IsEmpty())
	{
		Result.TeamId = ReadIni(XcodeSection, TEXT("CodeSigningTeam"));
		Result.bAutomaticSigning = ReadIniBool(XcodeSection, TEXT("bUseAutomaticCodeSigning"));
		Result.SigningIdentity = ReadIni(XcodeSection, TEXT("IOSSigningIdentity"));
		Result.ProvisioningProfile = ReadProvisioningProfile();
	}
	else
	{
		Result.TeamId = Profile.TeamId;
		Result.bAutomaticSigning = Profile.Signing == EOneSdkIosSigning::Automatic;
		Result.SigningIdentity = Pick(Profile.SigningIdentity, ReadIni(XcodeSection, TEXT("IOSSigningIdentity")));
		Result.ProvisioningProfile = Profile.ProvisioningProfile.IsEmpty() ? ReadProvisioningProfile() : ToEngineProvisioningProfile(Profile.ProvisioningProfile);
	}
	return Result;
}

FString FOneSdkIosApplier::ResolveProvisioningProfileFile(const FString& EnginePath)
{
	if (EnginePath.StartsWith(TEXT("/Game/")))
	{
		return FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / EnginePath.RightChop(6));
	}
	if (EnginePath.StartsWith(TEXT("/Engine/")))
	{
		return FPaths::ConvertRelativePathToFull(FPaths::EngineDir() / EnginePath.RightChop(8));
	}
	return FPaths::IsRelative(EnginePath) ? FPaths::ConvertRelativePathToFull(FPaths::EngineDir() / TEXT("Binaries/Mac") / EnginePath) : EnginePath;
}

bool FOneSdkIosApplier::Apply(TArray<FString>& OutLog)
{
	const FOneSdkAppStoreProfile& Profile = GetDefault<UOneSdkSettings>()->AppStoreProfile;

	// Keys to write, per section. Only keys whose value differs are added. The engine has the bundle ID, team and signing mode in both sections:
	// Xcode builds read the Xcode project settings, and other engine tools still read the iOS settings
	TArray<TPair<FString, FString>> IosValues;
	TArray<TPair<FString, FString>> XcodeValues;
	auto SetString = [](TArray<TPair<FString, FString>>& Values, const TCHAR* Section, const TCHAR* Key, const FString& Wanted)
	{
		if (ReadIni(Section, Key) == Wanted)
		{
			return false;
		}
		Values.Add(TPair<FString, FString>(FString(Key), Wanted));
		return true;
	};
	auto SetBool = [](TArray<TPair<FString, FString>>& Values, const TCHAR* Section, const TCHAR* Key, bool bWanted)
	{
		if (ReadIniBool(Section, Key) == bWanted)
		{
			return false;
		}
		Values.Add(TPair<FString, FString>(FString(Key), FString(bWanted ? TEXT("True") : TEXT("False"))));
		return true;
	};

	if (!Profile.BundleId.IsEmpty())
	{
		bool bChanged = SetString(XcodeValues, XcodeSection, TEXT("BundleIdentifier"), Profile.BundleId);
		bChanged |= SetString(IosValues, IosSection, TEXT("BundleIdentifier"), Profile.BundleId);
		if (bChanged)
		{
			OutLog.Add(FString::Printf(TEXT("Bundle ID = %s"), *Profile.BundleId));
		}
	}
	if (!Profile.AppName.IsEmpty() && SetString(IosValues, IosSection, TEXT("BundleDisplayName"), Profile.AppName))
	{
		OutLog.Add(FString::Printf(TEXT("App name = %s"), *Profile.AppName));
	}
	if (!Profile.Version.IsEmpty() && SetString(IosValues, IosSection, TEXT("VersionInfo"), Profile.Version))
	{
		OutLog.Add(FString::Printf(TEXT("Version = %s"), *Profile.Version));
	}

	// Signing is applied as a whole, and only when the profile has a team ID
	if (!Profile.TeamId.IsEmpty())
	{
		const bool bAutomatic = Profile.Signing == EOneSdkIosSigning::Automatic;
		bool bChanged = SetString(XcodeValues, XcodeSection, TEXT("CodeSigningTeam"), Profile.TeamId);
		bChanged |= SetString(IosValues, IosSection, TEXT("IOSTeamID"), Profile.TeamId);
		bChanged |= SetBool(XcodeValues, XcodeSection, TEXT("bUseAutomaticCodeSigning"), bAutomatic);
		bChanged |= SetBool(IosValues, IosSection, TEXT("bAutomaticSigning"), bAutomatic);
		if (!bAutomatic)
		{
			if (!Profile.SigningIdentity.IsEmpty())
			{
				bChanged |= SetString(XcodeValues, XcodeSection, TEXT("IOSSigningIdentity"), Profile.SigningIdentity);
			}
			if (!Profile.ProvisioningProfile.IsEmpty())
			{
				bChanged |= SetString(XcodeValues, XcodeSection, TEXT("IOSProvisioningProfile"), ProvisioningProfileIniValue(ToEngineProvisioningProfile(Profile.ProvisioningProfile)));
			}
		}
		if (bChanged)
		{
			OutLog.Add(bAutomatic
				? FString::Printf(TEXT("Signing = automatic, team %s"), *Profile.TeamId)
				: FString::Printf(TEXT("Signing = manual, team %s (identity %s, provisioning profile %s)"), *Profile.TeamId,
					*GetEffective().SigningIdentity, *GetEffective().ProvisioningProfile));
		}
	}

	if (!IosValues.IsEmpty() || !XcodeValues.IsEmpty())
	{
		const FString DefaultIni = FPaths::ConvertRelativePathToFull(FPaths::ProjectConfigDir() / TEXT("DefaultEngine.ini"));
		if ((!XcodeValues.IsEmpty() && !FOneSdkEditorUtils::SetIniValues(DefaultIni, XcodeSection, XcodeValues))
			|| (!IosValues.IsEmpty() && !FOneSdkEditorUtils::SetIniValues(DefaultIni, IosSection, IosValues)))
		{
			OutLog.Add(TEXT("Cannot write Config/DefaultEngine.ini"));
			return false;
		}
		ReloadEngineIni();
	}

	return WriteIcons(Profile, OutLog);
}

TArray<FString> FOneSdkIosApplier::FindMismatches()
{
	const FOneSdkAppStoreProfile& Profile = GetDefault<UOneSdkSettings>()->AppStoreProfile;

	// Empty profile fields mean "leave unchanged", so they are not compared
	TArray<FString> Mismatches;
	auto Compare = [&Mismatches](const TCHAR* Name, const FString& Current, const FString& Wanted)
	{
		if (!Wanted.IsEmpty() && Current != Wanted)
		{
			Mismatches.AddUnique(Name);
		}
	};
	Compare(TEXT("bundle ID"), ReadIni(XcodeSection, TEXT("BundleIdentifier")), Profile.BundleId);
	Compare(TEXT("bundle ID"), ReadIni(IosSection, TEXT("BundleIdentifier")), Profile.BundleId);
	Compare(TEXT("app name"), ReadIni(IosSection, TEXT("BundleDisplayName")), Profile.AppName);
	Compare(TEXT("version"), ReadIni(IosSection, TEXT("VersionInfo")), Profile.Version);
	if (!Profile.TeamId.IsEmpty())
	{
		Compare(TEXT("team ID"), ReadIni(XcodeSection, TEXT("CodeSigningTeam")), Profile.TeamId);
		Compare(TEXT("team ID"), ReadIni(IosSection, TEXT("IOSTeamID")), Profile.TeamId);
		const bool bAutomatic = Profile.Signing == EOneSdkIosSigning::Automatic;
		if (ReadIniBool(XcodeSection, TEXT("bUseAutomaticCodeSigning")) != bAutomatic || ReadIniBool(IosSection, TEXT("bAutomaticSigning")) != bAutomatic)
		{
			Mismatches.Add(TEXT("signing"));
		}
		if (!bAutomatic)
		{
			Compare(TEXT("signing identity"), ReadIni(XcodeSection, TEXT("IOSSigningIdentity")), Profile.SigningIdentity);
			if (!Profile.ProvisioningProfile.IsEmpty())
			{
				Compare(TEXT("provisioning profile"), ReadIni(XcodeSection, TEXT("IOSProvisioningProfile")), ProvisioningProfileIniValue(ToEngineProvisioningProfile(Profile.ProvisioningProfile)));
			}
		}
	}
	return Mismatches;
}

bool FOneSdkIosApplier::LoadIconSource(const FOneSdkAppStoreProfile& Profile, FImage& OutImage, FString& OutError)
{
	const FString& IconPath = Profile.Icon.FilePath;
	const FString FullPath = FPaths::IsRelative(IconPath) ? FPaths::ConvertRelativePathToFull(FPaths::ProjectDir(), IconPath) : IconPath;

	FImage Loaded;
	if (!FImageUtils::LoadImage(*FullPath, Loaded))
	{
		OutError = FString::Printf(TEXT("Cannot read the icon source: %s"), *IconPath);
		return false;
	}
	if (Loaded.SizeX != Loaded.SizeY || Loaded.SizeX < MinIosIconSize)
	{
		OutError = FString::Printf(TEXT("The icon source must be square and at least %dpx: %s (%dx%d)"), MinIosIconSize, *IconPath, Loaded.SizeX, Loaded.SizeY);
		return false;
	}

	Loaded.CopyTo(OutImage, ERawImageFormat::BGRA8, EGammaSpace::sRGB);
	for (const FColor& Pixel : OutImage.AsBGRA8())
	{
		if (Pixel.A != 255)
		{
			OutError = FString::Printf(TEXT("The icon source has transparent pixels, which the App Store does not accept: %s"), *IconPath);
			return false;
		}
	}
	return true;
}

bool FOneSdkIosApplier::WriteIcons(const FOneSdkAppStoreProfile& Profile, TArray<FString>& OutLog)
{
	if (Profile.Icon.FilePath.IsEmpty())
	{
		return true;
	}

	FImage Source;
	FString Error;
	if (!LoadIconSource(Profile, Source, Error))
	{
		OutLog.Add(Error);
		return false;
	}

	const FString SetDir = FPaths::ProjectDir() / IconSetDir();
	IFileManager::Get().MakeDirectory(*SetDir, true);

	int32 Written = 0;
	for (const FIconFile& Icon : IconFiles)
	{
		FImage Resized;
		if (Source.SizeX == Icon.Size)
		{
			Resized = Source;
		}
		else
		{
			FOneSdkEditorUtils::ResizeIcon(Source, Icon.Size, Resized);
		}

		TArray<uint8> Png;
		const FString IconPath = SetDir / Icon.Name;
		if (!EncodeRgbPng(Resized, Png))
		{
			OutLog.Add(FString::Printf(TEXT("Cannot make the icon: %s"), *IconPath));
			return false;
		}
		// A file that is already the same is left alone, so source control and Xcode see no change
		TArray<uint8> Existing;
		if (IFileManager::Get().FileExists(*IconPath) && FFileHelper::LoadFileToArray(Existing, *IconPath) && Existing == Png)
		{
			continue;
		}
		if (!FFileHelper::SaveArrayToFile(Png, *IconPath))
		{
			OutLog.Add(FString::Printf(TEXT("Cannot write the icon: %s"), *IconPath));
			return false;
		}
		++Written;
	}

	// The catalog files that name the icons. An existing icon set description is kept: the project may have added to it
	const FString SetContentsPath = SetDir / TEXT("Contents.json");
	if (!WriteTextIfMissing(SetContentsPath, IconSetContents) || !WriteTextIfMissing(FPaths::GetPath(SetDir) / TEXT("Contents.json"), CatalogContents))
	{
		OutLog.Add(FString::Printf(TEXT("Cannot write the icon catalog: %s"), *SetDir));
		return false;
	}
	FString SetContents;
	FFileHelper::LoadFileToString(SetContents, *SetContentsPath);
	for (const FIconFile& Icon : IconFiles)
	{
		if (!SetContents.Contains(Icon.Name))
		{
			OutLog.Add(FString::Printf(TEXT("%s/Contents.json does not list %s, so that icon is not used. Delete Contents.json and apply again to make the standard one"), *IconSetDir(), Icon.Name));
		}
	}

	if (Written > 0)
	{
		OutLog.Add(FString::Printf(TEXT("Icon = %s -> %s"), *Profile.Icon.FilePath, *IconSetDir()));
	}
	return true;
}

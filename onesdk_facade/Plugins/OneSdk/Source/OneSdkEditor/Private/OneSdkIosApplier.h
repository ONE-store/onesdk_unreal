// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "OneSdkSettings.h"

struct FImage;

/**
 * Writes the iOS store profile (App Store) to the project. Called when the profile is edited in Project Settings, before the iOS Build
 * buttons there start a build, and by the OneSdkApplyStore commandlet (-Store=AppStore).
 *
 *  - Puts the profile's bundle ID, app name, version and signing (team ID, automatic or manual, signing identity, provisioning profile)
 *    into the iOS and Xcode project settings in DefaultEngine.ini
 *  - Makes the app icons from the source icon and writes them to Build/IOS/Resources/Assets.xcassets (AppIcon)
 *
 * iOS has one store, so there is no store to switch to: unlike the Android stores, the profile is written to the project and stays there
 * (no override for one build, nothing to restore).
 *
 * The engine's iOS settings are read and written by section and key name, not through UIOSRuntimeSettings and UXcodeProjectSettings,
 * so the plugin builds on an engine installed without its iOS and Mac modules
 */
struct FOneSdkIosApplier
{
	/** Values the iOS build will use: the profile's value if set, otherwise the current project setting */
	struct FEffective
	{
		FString BundleId;
		FString AppName;
		FString Version;
		FString TeamId;
		bool bAutomaticSigning = true;
		FString SigningIdentity;
		/** As the engine reads it: a .mobileprovision path, either /Game/<path in the project folder> or absolute */
		FString ProvisioningProfile;
	};

	/** Saves to DefaultEngine.ini and writes the app icons. Changes and problems go to OutLog, one per line */
	static bool Apply(TArray<FString>& OutLog);

	/** Fields where the project settings differ from the profile (readable names). Empty means the profile is applied */
	static TArray<FString> FindMismatches();

	static FEffective GetEffective();

	/**
	 * Loads the profile's icon source as BGRA8 and checks it: square, 1024px or larger, no transparent pixels (App Store rule).
	 * Returns false with the reason in OutError
	 */
	static bool LoadIconSource(const FOneSdkAppStoreProfile& Profile, FImage& OutImage, FString& OutError);

	/** Folder of the app icon set, relative to the project: Build/IOS/Resources/Assets.xcassets/AppIcon.appiconset */
	static FString IconSetDir();

	/** Full path of the file FEffective::ProvisioningProfile points to, resolved the way the engine's build tool resolves it */
	static FString ResolveProvisioningProfileFile(const FString& EnginePath);

private:
	static bool WriteIcons(const FOneSdkAppStoreProfile& Profile, TArray<FString>& OutLog);
};

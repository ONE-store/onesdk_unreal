// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "UObject/SoftObjectPath.h"
#include "OneSdkPurchaseTypes.h"
#include "OneSdkSettings.generated.h"

/** Store modules included in the build. Decides which adapters (Java, SDK, manifest) go into the Android build */
UENUM()
enum class EOneSdkFlavor : uint8
{
	/** ONE store purchase and license only */
	OneStore	UMETA(DisplayName = "ONE store only"),
	/** Google Play Billing only */
	GooglePlay	UMETA(DisplayName = "Google Play only"),
	/** Both store modules (test only). ONEsdk core picks the adapter */
	All			UMETA(DisplayName = "ONE store + Google Play"),
};

/** How the iOS app is signed */
UENUM()
enum class EOneSdkIosSigning : uint8
{
	/** Xcode makes and renews the certificate and the provisioning profile. Needs an account of the team signed in to Xcode (Settings > Accounts) */
	Automatic,
	/** Signed with Signing Identity and Provisioning Profile */
	Manual,
};

/** Per-store app info for the Android stores. Apply Store writes it to the Android settings and the launcher icon */
USTRUCT()
struct FOneSdkStoreProfile
{
	GENERATED_BODY()

	/** Android package name (applicationId). Empty = leave unchanged */
	UPROPERTY(config, EditAnywhere, Category = "Store")
	FString PackageName;

	/** App name shown in the launcher. Empty = leave unchanged */
	UPROPERTY(config, EditAnywhere, Category = "Store")
	FString AppName;

	/** Source PNG for the launcher icon (square, 192px or larger, 1024px recommended). Resized icon.png files are written to Build/Android/res. Empty = leave unchanged */
	UPROPERTY(config, EditAnywhere, Category = "Store", meta = (FilePathFilter = "png", RelativeToGameDir))
	FFilePath Icon;

	/**
	 * Signing keystore file name under Build/Android/ (e.g. release.jks). Empty = leave unchanged.
	 * Passwords are not stored here: put KeyStorePassword= and KeyPassword= in Config/UserEngine.ini (not committed)
	 * under [OneSdkSigning.OneStore] / [OneSdkSigning.GooglePlay]. Keep a section per store even when both stores use the same keystore
	 * (Release Check reports an error otherwise)
	 */
	UPROPERTY(config, EditAnywhere, Category = "Store")
	FString KeyStore;

	/** Key alias in the keystore. Empty = leave unchanged */
	UPROPERTY(config, EditAnywhere, Category = "Store")
	FString KeyAlias;

	/** versionCode (Android Store Version). Increase it for every upload to this store. 0 = leave unchanged */
	UPROPERTY(config, EditAnywhere, Category = "Store", meta = (ClampMin = "0"))
	int32 VersionCode = 0;

	/** versionName (Android Version Display Name). Empty = leave unchanged */
	UPROPERTY(config, EditAnywhere, Category = "Store")
	FString VersionName;

	/** targetSdkVersion, when stores require different levels (e.g. Google Play 36). 0 = leave unchanged */
	UPROPERTY(config, EditAnywhere, Category = "Store", meta = (ClampMin = "0"))
	int32 TargetSdkVersion = 0;
};

/**
 * App info for the iOS build (App Store). iOS has one store, so there is nothing to choose or apply: the values are written to the
 * iOS project settings and the app icon catalog when they are edited in Project Settings, and again before the ONEsdk iOS builds
 */
USTRUCT()
struct FOneSdkAppStoreProfile
{
	GENERATED_BODY()

	/** Bundle ID (CFBundleIdentifier), e.g. com.company.game. Empty = leave unchanged */
	UPROPERTY(config, EditAnywhere, Category = "Store", meta = (DisplayName = "Bundle ID"))
	FString BundleId;

	/** App name shown on the home screen (CFBundleDisplayName). Empty = leave unchanged */
	UPROPERTY(config, EditAnywhere, Category = "Store")
	FString AppName;

	/**
	 * Source PNG for the app icon (square, 1024px or larger, no transparent pixels). Resized icons are written to
	 * Build/IOS/Resources/Assets.xcassets (AppIcon). Empty = leave unchanged
	 */
	UPROPERTY(config, EditAnywhere, Category = "Store", meta = (FilePathFilter = "png", RelativeToGameDir))
	FFilePath Icon;

	/**
	 * Version (CFBundleShortVersionString): one to three numbers, such as 1.2.0. Empty = leave unchanged.
	 * The build number (CFBundleVersion) is not set here: it goes up by one with every packaging
	 */
	UPROPERTY(config, EditAnywhere, Category = "Store")
	FString Version;

	/** Apple Developer team ID (10 characters, shown in Membership details at developer.apple.com). Empty = leave all signing settings unchanged */
	UPROPERTY(config, EditAnywhere, Category = "Store", meta = (DisplayName = "Team ID"))
	FString TeamId;

	/** Automatic or manual signing. Applied only when Team ID is set */
	UPROPERTY(config, EditAnywhere, Category = "Store")
	EOneSdkIosSigning Signing = EOneSdkIosSigning::Automatic;

	/** Manual signing: name of the certificate, or its beginning (e.g. Apple Distribution). Empty = leave unchanged */
	UPROPERTY(config, EditAnywhere, Category = "Store", meta = (EditCondition = "Signing == EOneSdkIosSigning::Manual"))
	FString SigningIdentity;

	/** Manual signing: path of the .mobileprovision file (relative to the project folder, or absolute). Empty = leave unchanged */
	UPROPERTY(config, EditAnywhere, Category = "Store", meta = (EditCondition = "Signing == EOneSdkIosSigning::Manual"))
	FString ProvisioningProfile;
};

/**
 * ONEsdk settings (DefaultEngine.ini [/Script/OneSdk.OneSdkSettings]).
 * Build.cs reads Flavor at build time. After changing it, clear the Android build cache and package again (Apply Store does this).
 * The ONESDK_FLAVOR environment variable (OneStore, GooglePlay, All) overrides the setting.
 */
UCLASS(config = Engine, defaultconfig, meta = (DisplayName = "ONEsdk"))
class ONESDK_API UOneSdkSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UOneSdkSettings();

	virtual FName GetContainerName() const override { return TEXT("Project"); }
	virtual FName GetCategoryName() const override { return TEXT("Plugins"); }

	/** Store modules included in the Android build. In the editor, change it only with Apply Store in Android Store Profiles (applies that store's profile and clears the Android build cache) */
	UPROPERTY(config, EditAnywhere, Category = "Build", meta = (ConfigRestartRequired = true))
	EOneSdkFlavor Flavor = EOneSdkFlavor::All;

	/** Maven repository URL for ONEsdk. Empty = Maven Central. For a repository that needs credentials, set onesdkMavenUser / onesdkMavenPassword in ~/.gradle/gradle.properties */
	UPROPERTY(config, EditAnywhere, Category = "Build")
	FString OneSdkMavenUrl;

	/** ONEsdk BOM version. The BOM sets the module versions */
	UPROPERTY(config, EditAnywhere, Category = "Build")
	FString OneSdkVersion = TEXT("1.0.0");

	/** License key from the ONE store Developer Center. Used for purchase signature verification (optional) and the license check (required). Builds with ONE store pass it to purchases */
	UPROPERTY(config, EditAnywhere, Category = "ONE store")
	FString OneStorePublicKey;

	/** ONEsdk verbose log (OneSdk.setDebugLog, includes the ONE store SDK log). In release builds turn it on only to investigate: purchase tokens and signatures are logged */
	UPROPERTY(config, EditAnywhere, Category = "Debug")
	bool bDebugLog = false;

	/**
	 * Sets the onestore:dev_option meta-data in AndroidManifest.xml. For testing only - keep None for release builds.
	 * Empty = Korea (production), onestore_01 = Global. onestore_02 (United States) can be set only in the ini.
	 * The editor shows it as the Test Store dropdown (None, Global). When set, Release Check reports an error and Build Release AAB is blocked
	 */
	UPROPERTY(config, EditAnywhere, Category = "ONE store", meta = (DisplayName = "Test Store"))
	FString OneStoreDevOption;

	/** Package name, app name, icon, signing key and version for ONE store builds (Flavor OneStore and All) */
	UPROPERTY(config, EditAnywhere, Category = "Android Store Profiles", meta = (DisplayName = "ONE store"))
	FOneSdkStoreProfile OneStoreProfile;

	/** Package name, app name, icon, signing key and version for Google Play builds (Flavor GooglePlay) */
	UPROPERTY(config, EditAnywhere, Category = "Android Store Profiles", meta = (DisplayName = "Google Play"))
	FOneSdkStoreProfile GooglePlayProfile;

	/** Bundle ID, app name, icon, version and signing for the iOS build. iOS has one store (App Store), so Flavor and the profiles above do not apply to it */
	UPROPERTY(config, EditAnywhere, Category = "iOS Store Profile", meta = (DisplayName = "App Store"))
	FOneSdkAppStoreProfile AppStoreProfile;

	/** Store profile used by a Flavor. All uses the ONE store profile */
	const FOneSdkStoreProfile& GetStoreProfile(EOneSdkFlavor InFlavor) const
	{
		return InFlavor == EOneSdkFlavor::GooglePlay ? GooglePlayProfile : OneStoreProfile;
	}
};

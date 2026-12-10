// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Engine/EngineTypes.h"
#include "ONEstoreOnlineTypes.h"
#include "ONEstoreRuntimeSettings.generated.h"

/**
 * Plain copy of the settings read straight from GEngineIni.
 *
 * Online subsystems are created while the OnlineSubsystem module starts up, before UObject classes are
 * registered, so GetDefault<UONEstoreRuntimeSettings>() must not be used on those paths. Load() once in
 * Init() and keep the snapshot.
 */
struct ONESTOREONLINECOMMON_API FONEstoreSettingsSnapshot
{
	// ---- from the settings
	FString LicenseKey;
	bool bDisableLocalAcknowledgeAndConsume = false;
	bool bEnableAppLicenseCheck = false;
	/** bDebugLog: Debug, otherwise Info */
	EONEstoreLogLevel LogLevel = EONEstoreLogLevel::Info;

	// ---- fixed behavior (not settings)
	/** The deprecated AUTO (monthly) product type is left out of owned-purchase queries */
	bool bIncludeAutoProducts = false;
	/** getStoreInfo() right after connecting; the storeCode goes into receipt ValidationInfo */
	bool bQueryStoreInfoOnConnect = true;
	/** Owned purchases are queried again when the app returns to the foreground (OnUnexpectedPurchaseReceipt) */
	bool bQueryReceiptsOnResume = true;
	/** RESULT_NEED_LOGIN / RESULT_NEED_UPDATE on a user operation: run the ONE store flow and retry once */
	bool bAutoResolveLoginAndUpdate = true;
	float ConnectTimeoutSeconds = 15.f;
	float CheckoutTimeoutSeconds = 600.f;
	/** Plugin-driven license checks (QueryEntitlements, GetUserPrivilege) use queryLicense(); QueryAppLicense(bStrict) picks per call */
	bool bStrictLicenseCheck = false;
	/** With the app license check on, GetUserPrivilege(CanPlay) reports the license result */
	bool bGateCanPlayOnLicense = true;
	/** A granted license is reused this long by GetUserPrivilege() and non-forced queries */
	float LicenseCacheSeconds = 600.f;
	float LicenseCheckTimeoutSeconds = 20.f;

	/** Ini section written by UONEstoreRuntimeSettings. */
	static const TCHAR* Section() { return TEXT("/Script/ONEstoreOnlineCommon.ONEstoreRuntimeSettings"); }

	static FONEstoreSettingsSnapshot Load();
};

/**
 * Per-store app info for Android builds. Project Settings > Plugins > ONE store Online Subsystem > Store Profiles:
 * Apply Store writes it to the Android settings and the launcher icons, the Build buttons apply it to one build only.
 * Empty / 0 fields mean "leave the Android setting unchanged".
 */
USTRUCT()
struct ONESTOREONLINECOMMON_API FONEstoreStoreProfile
{
	GENERATED_BODY()

	/** Android package name (applicationId). Must match the package registered in that store's console. Empty = leave unchanged */
	UPROPERTY(Config, EditAnywhere, Category = "Store")
	FString PackageName;

	/** App name shown in the launcher. Empty = leave unchanged */
	UPROPERTY(Config, EditAnywhere, Category = "Store")
	FString AppName;

	/** Source PNG for the launcher icon (square, 192px or larger, 1024px recommended). Resized icon.png files are written to Build/Android/res. Empty = leave unchanged */
	UPROPERTY(Config, EditAnywhere, Category = "Store", meta = (FilePathFilter = "png", RelativeToGameDir))
	FFilePath Icon;

	/**
	 * Signing keystore file name under Build/Android/ (e.g. release.jks). Empty = leave unchanged.
	 * Passwords are not stored here: put KeyStorePassword= and KeyPassword= in Config/UserEngine.ini (not committed)
	 * under [ONEstoreSigning.ONEstore] / [ONEstoreSigning.GooglePlay], one section per store even when both use the same keystore
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Store")
	FString KeyStore;

	/** Key alias in the keystore. Empty = leave unchanged */
	UPROPERTY(Config, EditAnywhere, Category = "Store")
	FString KeyAlias;

	/** versionCode (Android Store Version). Increase it for every upload to this store. 0 = leave unchanged */
	UPROPERTY(Config, EditAnywhere, Category = "Store", meta = (ClampMin = "0"))
	int32 VersionCode = 0;

	/** versionName (Android Version Display Name). Empty = leave unchanged */
	UPROPERTY(Config, EditAnywhere, Category = "Store")
	FString VersionName;

	/** targetSdkVersion, when the stores require different levels. 0 = leave unchanged */
	UPROPERTY(Config, EditAnywhere, Category = "Store", meta = (ClampMin = "0"))
	int32 TargetSdkVersion = 0;
};

/**
 * Project Settings > Plugins > ONE store Online Subsystem.
 * Saved to DefaultEngine.ini under [/Script/ONEstoreOnlineCommon.ONEstoreRuntimeSettings];
 * the UPL reads the same section at package time.
 */
UCLASS(Config = Engine, DefaultConfig, meta = (DisplayName = "ONE store Online Subsystem"))
class ONESTOREONLINECOMMON_API UONEstoreRuntimeSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UONEstoreRuntimeSettings();

	//~ UDeveloperSettings
	virtual FName GetCategoryName() const override { return TEXT("Plugins"); }

	static const UONEstoreRuntimeSettings& Get() { return *GetDefault<UONEstoreRuntimeSettings>(); }

	/**
	 * Base64 public key from the ONE store Developer Center. Passed to PurchaseClient.Builder.setBase64PublicKey()
	 * so the SDK verifies purchase signatures locally. Leave empty to skip local verification (verify on your server).
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Store", meta = (DisplayName = "License Key (Base64 Public Key)"))
	FString LicenseKey;

	/** Gradle dependency version for com.onestorecorp.sdk:sdk-iap. */
	UPROPERTY(Config, EditAnywhere, Category = "Store", AdvancedDisplay)
	FString SdkIapVersion = TEXT("21.04.00");

	/**
	 * When true FinalizePurchase() does nothing locally: your server is expected to consume/acknowledge
	 * through the ONE store server-to-server API using purchaseToken + storeCode from the receipt.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Store", meta = (DisplayName = "Server-side Consume / Acknowledge"))
	bool bDisableLocalAcknowledgeAndConsume = false;

	/**
	 * ONE store App License Checker (ALC). Adds com.onestorecorp.sdk:sdk-licensing to the APK and exposes the app
	 * license as IOnlineEntitlements (Id "app-license", ItemId = package name) and through
	 * IOnlineIdentity::GetUserPrivilege(CanPlay) (a grant is reused for 10 minutes). Needs the License Key. Changing it requires repackaging.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "App License", meta = (DisplayName = "Enable App License Check (ALC)"))
	bool bEnableAppLicenseCheck = false;

	/** Gradle dependency version for com.onestorecorp.sdk:sdk-licensing. */
	UPROPERTY(Config, EditAnywhere, Category = "App License", AdvancedDisplay, meta = (EditCondition = "bEnableAppLicenseCheck"))
	FString SdkLicensingVersion = TEXT("2.2.1");

	/** Package name, app name, icon, signing key and version for ONE store builds. Apply Store / Build buttons, ONEstoreApplyStore commandlet */
	UPROPERTY(Config, EditAnywhere, Category = "Store Profiles", meta = (DisplayName = "ONE store"))
	FONEstoreStoreProfile ONEstoreProfile;

	/** Package name, app name, icon, signing key and version for Google Play builds (the ONE store plugin is left out of them) */
	UPROPERTY(Config, EditAnywhere, Category = "Store Profiles", meta = (DisplayName = "Google Play"))
	FONEstoreStoreProfile GooglePlayProfile;

	/** ONE store SDK verbose log (Logger.setLogLevel DEBUG). Applied in non-shipping builds only; Shipping builds keep the SDK default */
	UPROPERTY(Config, EditAnywhere, Category = "Development", meta = (DisplayName = "Debug Log"))
	bool bDebugLog = false;

	/**
	 * Sets the onestore:dev_option meta-data in AndroidManifest.xml to connect to a ONE store test environment. For testing only.
	 * Empty = Korea (production), onestore_01 = Global. Other values, such as onestore_02 (United States), can be set only in the ini.
	 * The editor shows it as the Test Store dropdown. When set, Release Check reports an error and Build Release AAB is blocked,
	 * and the UPL leaves it out of Distribution builds.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Development", meta = (DisplayName = "Test Store"))
	FString DevOption;
};

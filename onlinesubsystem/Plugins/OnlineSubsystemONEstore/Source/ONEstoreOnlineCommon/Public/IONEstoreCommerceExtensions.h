// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "Features/IModularFeature.h"
#include "ONEstoreOnlineTypes.h"

/** (Code, Message, StoreCode) - Code 0 == success. */
DECLARE_DELEGATE_ThreeParams(FOnONEstoreStoreInfoComplete, int32 /*Code*/, const FString& /*Message*/, const FString& /*StoreCode*/);
/** (Code, Message) - Code 0 == success. */
DECLARE_DELEGATE_TwoParams(FOnONEstoreFlowComplete, int32 /*Code*/, const FString& /*Message*/);
/** (Code, Message, PurchaseToken, Action). */
DECLARE_DELEGATE_FourParams(FOnONEstoreRecurringComplete, int32 /*Code*/, const FString& /*Message*/, const FString& /*PurchaseToken*/, EONEstoreRecurringAction /*Action*/);
/** (License) - License.Status tells granted / denied / error. */
DECLARE_DELEGATE_OneParam(FOnONEstoreAppLicenseComplete, const FONEstoreAppLicense& /*License*/);
/** (Kind, Code, Message, PurchaseToken) - Code 0 == success. Kind tells consumed / acknowledged / already acknowledged. */
DECLARE_MULTICAST_DELEGATE_FourParams(FOnONEstoreFinalizeComplete, EONEstoreFinalizeKind /*Kind*/, int32 /*Code*/, const FString& /*Message*/, const FString& /*PurchaseToken*/);

/**
 * ONE store features that have no counterpart in the Online Subsystem interfaces.
 * Registered by FOnlineSubsystemONEstore as a modular feature so the platform-independent
 * ONEstoreOnlineCommon module (Blueprint library, async nodes) can reach it without linking
 * the Android-only module. Absent on platforms where the subsystem does not exist.
 */
class ONESTOREONLINECOMMON_API IONEstoreCommerceExtensions : public IModularFeature
{
public:
	static FName GetModularFeatureName()
	{
		static const FName FeatureName(TEXT("ONEstoreCommerceExtensions"));
		return FeatureName;
	}

	/** The registered implementation, or nullptr when the ONE store subsystem is not running. */
	static IONEstoreCommerceExtensions* Get();

	virtual ~IONEstoreCommerceExtensions() = default;

	/** PurchaseClient is built and connected. */
	virtual bool IsReady() const = 0;

	/** StoreEnvironment.getStoreType(): works before the connection is established. */
	virtual EONEstoreStoreType GetStoreType() const = 0;

	/** storeCode fetched right after connect; empty until then. */
	virtual FString GetCachedStoreCode() const = 0;

	/** getStoreInfoAsync(). */
	virtual void QueryStoreInfo(const FOnONEstoreStoreInfoComplete& Delegate) = 0;

	/** launchManageSubscription(): empty token opens the full subscription list. Fire-and-forget. */
	virtual bool LaunchManageSubscription(const FString& PurchaseToken) = 0;

	/** launchUpdateOrInstallFlow(): prompts the user to install/update the ONE store service app. */
	virtual void LaunchUpdateOrInstall(const FOnONEstoreFlowComplete& Delegate) = 0;

	/** manageRecurringProductAsync() for the deprecated AUTO product type. */
	virtual void ManageRecurringProduct(const FString& PurchaseToken, EONEstoreRecurringAction Action, const FOnONEstoreRecurringComplete& Delegate) = 0;

	/** bEnableAppLicenseCheck was on when the APK was packaged and the license helper is bound. */
	virtual bool IsAppLicenseCheckEnabled() const = 0;

	/** Last app license result (Status == Unknown before the first check). */
	virtual FONEstoreAppLicense GetCachedAppLicense() const = 0;

	/**
	 * AppLicenseChecker.queryLicense() / strictQueryLicense(). Without bForceRefresh a granted license younger than
	 * the cache time (10 minutes) is returned at once. Same answer as IOnlineEntitlements, plus the raw license/signature.
	 */
	virtual void QueryAppLicense(bool bStrict, bool bForceRefresh, const FOnONEstoreAppLicenseComplete& Delegate) = 0;

	/** Logger.setLogLevel(). */
	virtual void SetLogLevel(EONEstoreLogLevel Level) = 0;

	/**
	 * Fires when IOnlinePurchase::FinalizePurchase() gets its answer: consume for INAPP, acknowledge for SUBS.
	 * The engine interface has no completion delegate for it, so a failed consume is otherwise visible only in the log.
	 */
	virtual FOnONEstoreFinalizeComplete& OnFinalizeComplete() = 0;
};

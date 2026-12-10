// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "HAL/CriticalSection.h"
#include "ONEstoreOnlineTypes.h"
#include "OnlineSubsystemONEstoreTypes.h"

class FOnlineSubsystemONEstore;

/**
 * The only place that talks JNI.
 *
 * C++ -> Java: thin wrappers over the static methods bound in OnlineJniONEstoreStoreHelper.h.
 * Java -> C++: the native callbacks (defined in ONEstoreJavaBridge.cpp) convert their arguments to
 * plain value types on the JNI thread and hand a lambda to Dispatch(), which forwards it to the
 * subsystem's ExecuteNextTick() so all interface state is touched on the game thread only.
 *
 * Never resolves the subsystem through IOnlineSubsystem::Get() from a JNI thread: during shutdown that
 * path would re-create the subsystem through the factory. The dispatch target is set in Init() and
 * cleared under a lock as the first step of Shutdown().
 */
class FONEstoreJavaBridge
{
public:
	static FONEstoreJavaBridge& Get();

	/** Verifies the Java class and every bound method id. Logs each missing method. */
	bool Init();
	bool IsAvailable() const { return bAvailable; }

	void SetDispatchTarget(FOnlineSubsystemONEstore* InTarget);
	void ClearDispatchTarget();

	/** Queue work for the game thread. Dropped (with a log) when no subsystem is registered. */
	void Dispatch(TFunction<void(FOnlineSubsystemONEstore&)>&& Work);

	// ------------------------------------------------------------------ C++ -> Java
	bool Initialize(const FString& LicenseKey, int32 AndroidLogPriority, bool bIncludeAutoProducts);
	bool StartConnection();
	bool EndConnection();
	bool IsReady();
	bool QueryProductDetails(int32 RequestId, const TArray<FString>& ProductIds);
	bool LaunchPurchaseFlow(const FONEstorePurchaseFlowParams& Params);
	bool QueryPurchases(int32 RequestId);
	bool FinalizePurchase(const FString& PurchaseToken, EONEstoreProductType TypeHint);
	bool ManageRecurringProduct(int32 RequestId, const FString& PurchaseToken, EONEstoreRecurringAction Action);
	bool LaunchManageSubscription(const FString& PurchaseToken);
	bool GetStoreInfo(int32 RequestId);
	bool LaunchLoginFlow(int32 RequestId);
	bool LaunchUpdateOrInstall(int32 RequestId);
	int32 GetStoreType();
	bool SetLogLevel(int32 AndroidLogPriority);

	// ------------------------------------------------------------------ App License Checker (optional Java class)
	/** Verifies com.epicgames.unreal.ONEstoreLicenseHelper; the class is only packaged when bEnableAppLicenseCheck is set. */
	bool InitLicense();
	bool IsLicenseAvailable() const { return bLicenseAvailable; }
	bool InitializeLicense(const FString& LicenseKey);
	bool QueryLicense(int32 RequestId, bool bStrict);
	bool DestroyLicenseChecker();

private:
	FONEstoreJavaBridge() = default;

	FCriticalSection TargetLock;
	FOnlineSubsystemONEstore* Target = nullptr;
	bool bAvailable = false;
	bool bLicenseAvailable = false;
};

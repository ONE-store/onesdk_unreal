// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "Interfaces/OnlineEntitlementsInterface.h"
#include "ONEstoreOnlineTypes.h"
#include "ONEstoreCommerceTypes.h"
#include "OnlineSubsystemONEstorePackage.h"

class FOnlineSubsystemONEstore;

/**
 * IOnlineEntitlements backed by the ONE store App License Checker (ALC): the single entitlement is
 * the app itself.
 *
 * QueryEntitlements() runs AppLicenseChecker.queryLicense() (or strictQueryLicense() when
 * the caller asks for a strict check). A granted license becomes one FOnlineEntitlement — Id "app-license",
 * ItemId = package name, Namespace "onestore", Status "granted", attributes license/signature — so
 * GetItemEntitlement(<package name>) answers "does this user own the app". Denied clears the cache and
 * still counts as a successful query; SDK errors fail the query with "onestore.<code>".
 *
 * The same query also serves IOnlineIdentity::GetUserPrivilege(CanPlay) and the
 * IONEstoreCommerceExtensions license API, with a grant cached for 10 minutes so the
 * privilege check does not hit the store on every call. Concurrent callers are coalesced: the SDK
 * carries no request id, so only one check is ever in flight.
 */
class FOnlineEntitlementsONEstore : public IOnlineEntitlements
{
PACKAGE_SCOPE:

	explicit FOnlineEntitlementsONEstore(FOnlineSubsystemONEstore* InSubsystem);

	using FLicenseCallback = TFunction<void(const FONEstoreAppLicense&)>;

	/**
	 * Shared entry point. Returns a cached grant immediately when it is still fresh (unless bForceRefresh
	 * or bStrict); otherwise starts one Java query and calls every waiting callback with its result.
	 */
	void QueryAppLicense(bool bStrict, bool bForceRefresh, FLicenseCallback OnComplete);

	/** Last result, Status == Unknown before the first check. */
	const FONEstoreAppLicense& GetCachedLicense() const { return LastLicense; }

	/** Native callback, already on the game thread. Results for a request that is no longer pending are ignored. */
	void HandleLicenseResult(int32 RequestId, EONEstoreLicenseStatus Status, int32 ErrorCode, const FString& License,
		const FString& Signature, const FString& Message, const FString& PackageName);

	/** Fails the in-flight query after 20 seconds (LicenseCheckTimeoutSeconds). */
	void Tick(float DeltaTime);

	/** Shutdown: fails any waiting callbacks. */
	void Reset();

public:

	//~ Begin IOnlineEntitlements Interface
	virtual TSharedPtr<FOnlineEntitlement> GetEntitlement(const FUniqueNetId& UserId, const FUniqueEntitlementId& EntitlementId) override;
	virtual TSharedPtr<FOnlineEntitlement> GetItemEntitlement(const FUniqueNetId& UserId, const FString& ItemId) override;
	virtual void GetAllEntitlements(const FUniqueNetId& UserId, const FString& Namespace, TArray<TSharedRef<FOnlineEntitlement>>& OutUserEntitlements) override;
	virtual bool QueryEntitlements(const FUniqueNetId& UserId, const FString& Namespace, const FPagedQuery& Page = FPagedQuery()) override;
	//~ End IOnlineEntitlements Interface

private:
	struct FPendingQuery
	{
		int32 RequestId = 0;
		bool bStrict = false;
		double StartedAt = 0.0;
		TArray<FLicenseCallback> Callbacks;
	};

	bool IsLocalUser(const FUniqueNetId& UserId) const;
	bool IsGrantFresh() const;
	void StartQuery(bool bStrict, FLicenseCallback&& OnComplete);
	void Complete(FONEstoreAppLicense Result);

	FOnlineSubsystemONEstore* Subsystem;
	FONEstoreAppLicense LastLicense;
	TSharedPtr<FOnlineEntitlement> CachedEntitlement;
	TOptional<FPendingQuery> Pending;
};

typedef TSharedPtr<FOnlineEntitlementsONEstore, ESPMode::ThreadSafe> FOnlineEntitlementsONEstorePtr;

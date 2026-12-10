// Copyright One store Co., Ltd.

#include "OnlineEntitlementsONEstore.h"
#include "OnlineSubsystemONEstore.h"
#include "OnlineIdentityONEstore.h"
#include "ONEstoreJavaBridge.h"
#include "OnlineSubsystem.h"

FOnlineEntitlementsONEstore::FOnlineEntitlementsONEstore(FOnlineSubsystemONEstore* InSubsystem)
	: Subsystem(InSubsystem)
{
}

// ---------------------------------------------------------------- IOnlineEntitlements

TSharedPtr<FOnlineEntitlement> FOnlineEntitlementsONEstore::GetEntitlement(const FUniqueNetId& UserId, const FUniqueEntitlementId& EntitlementId)
{
	if (IsLocalUser(UserId) && CachedEntitlement.IsValid() && CachedEntitlement->Id == EntitlementId)
	{
		return CachedEntitlement;
	}
	return nullptr;
}

TSharedPtr<FOnlineEntitlement> FOnlineEntitlementsONEstore::GetItemEntitlement(const FUniqueNetId& UserId, const FString& ItemId)
{
	// ItemId is the package name; accept the entitlement id too so callers need not know the package.
	if (IsLocalUser(UserId) && CachedEntitlement.IsValid() && (CachedEntitlement->ItemId == ItemId || CachedEntitlement->Id == ItemId))
	{
		return CachedEntitlement;
	}
	return nullptr;
}

void FOnlineEntitlementsONEstore::GetAllEntitlements(const FUniqueNetId& UserId, const FString& Namespace, TArray<TSharedRef<FOnlineEntitlement>>& OutUserEntitlements)
{
	OutUserEntitlements.Reset();
	if (IsLocalUser(UserId) && CachedEntitlement.IsValid() && (Namespace.IsEmpty() || Namespace.Equals(CachedEntitlement->Namespace, ESearchCase::IgnoreCase)))
	{
		OutUserEntitlements.Add(CachedEntitlement.ToSharedRef());
	}
}

bool FOnlineEntitlementsONEstore::QueryEntitlements(const FUniqueNetId& UserId, const FString& Namespace, const FPagedQuery& /*Page*/)
{
	if (!IsLocalUser(UserId))
	{
		UE_LOG_ONLINE_ENTITLEMENT(Warning, TEXT("ONEstore: QueryEntitlements for unknown user %s"), *UserId.ToDebugString());
		return false;
	}
	if (!Namespace.IsEmpty() && !Namespace.Equals(ONEstore::License::Namespace, ESearchCase::IgnoreCase))
	{
		UE_LOG_ONLINE_ENTITLEMENT(Warning, TEXT("ONEstore: QueryEntitlements namespace '%s' is not served (use '' or '%s')"), *Namespace, ONEstore::License::Namespace);
		return false;
	}

	const FUniqueNetIdRef UserIdRef = UserId.AsShared();
	const FString LocalNamespace = Namespace;
	// An explicit query always talks to the store: callers use it to refresh.
	QueryAppLicense(Subsystem->GetSettings().bStrictLicenseCheck, /*bForceRefresh*/ true, [this, UserIdRef, LocalNamespace](const FONEstoreAppLicense& Result)
	{
		const bool bSuccess = Result.Status == EONEstoreLicenseStatus::Granted || Result.Status == EONEstoreLicenseStatus::Denied;
		const FString Error = bSuccess ? FString() : FString::Printf(TEXT("%s: %s"), *ONEstore::MakeErrorRaw(Result.ErrorCode), *Result.ErrorMessage);
		UE_LOG_ONLINE_ENTITLEMENT(Log, TEXT("ONEstore: QueryEntitlements -> %s"), *Result.ToDebugString());
		TriggerOnQueryEntitlementsCompleteDelegates(bSuccess, *UserIdRef, LocalNamespace, Error);
	});
	return true;
}

// ---------------------------------------------------------------- shared query

void FOnlineEntitlementsONEstore::QueryAppLicense(bool bStrict, bool bForceRefresh, FLicenseCallback OnComplete)
{
	if (!bStrict && !bForceRefresh && IsGrantFresh())
	{
		const FONEstoreAppLicense Copy = LastLicense;
		Subsystem->ExecuteNextTick([OnComplete = MoveTemp(OnComplete), Copy]()
		{
			OnComplete(Copy);
		});
		return;
	}
	if (Pending.IsSet())
	{
		// Coalesce: the SDK cannot switch modes mid-query, so a strict caller shares whatever is in flight.
		Pending->Callbacks.Add(MoveTemp(OnComplete));
		return;
	}
	StartQuery(bStrict, MoveTemp(OnComplete));
}

void FOnlineEntitlementsONEstore::StartQuery(bool bStrict, FLicenseCallback&& OnComplete)
{
	FPendingQuery& Query = Pending.Emplace();
	Query.RequestId = Subsystem->AllocateRequestId();
	Query.bStrict = bStrict;
	Query.StartedAt = FPlatformTime::Seconds();
	Query.Callbacks.Add(MoveTemp(OnComplete));

	UE_LOG_ONLINE_ENTITLEMENT(Log, TEXT("ONEstore: %s (request %d)"), bStrict ? TEXT("strictQueryLicense") : TEXT("queryLicense"), Query.RequestId);
	if (!FONEstoreJavaBridge::Get().QueryLicense(Query.RequestId, bStrict))
	{
		const int32 RequestId = Query.RequestId;
		Subsystem->ExecuteNextTick([this, RequestId]()
		{
			HandleLicenseResult(RequestId, EONEstoreLicenseStatus::Error, static_cast<int32>(EONEstoreResponseCode::PluginLicenseUnavailable),
				FString(), FString(), TEXT("ONEstoreLicenseHelper.queryLicense() could not be invoked"), FString());
		});
	}
}

void FOnlineEntitlementsONEstore::HandleLicenseResult(int32 RequestId, EONEstoreLicenseStatus Status, int32 ErrorCode, const FString& License,
	const FString& Signature, const FString& Message, const FString& PackageName)
{
	if (!Pending.IsSet() || Pending->RequestId != RequestId)
	{
		UE_LOG_ONLINE_ENTITLEMENT(Verbose, TEXT("ONEstore: license result for request %d is not pending - ignored"), RequestId);
		return;
	}

	FONEstoreAppLicense Result;
	Result.Status = Status;
	Result.bStrict = Pending->bStrict;
	Result.PackageName = PackageName;
	Result.CheckedAt = FDateTime::UtcNow();
	if (Status == EONEstoreLicenseStatus::Granted)
	{
		Result.License = License;
		Result.Signature = Signature;
	}
	else if (Status == EONEstoreLicenseStatus::Error)
	{
		Result.ErrorCode = ErrorCode;
		Result.ErrorMessage = Message;
	}
	Complete(MoveTemp(Result));
}

void FOnlineEntitlementsONEstore::Tick(float /*DeltaTime*/)
{
	if (Pending.IsSet() && FPlatformTime::Seconds() - Pending->StartedAt > Subsystem->GetSettings().LicenseCheckTimeoutSeconds)
	{
		UE_LOG_ONLINE_ENTITLEMENT(Warning, TEXT("ONEstore: license check request %d timed out"), Pending->RequestId);
		FONEstoreAppLicense Failed;
		Failed.Status = EONEstoreLicenseStatus::Error;
		Failed.bStrict = Pending->bStrict;
		Failed.ErrorCode = static_cast<int32>(EONEstoreResponseCode::PluginLicenseTimeout);
		Failed.ErrorMessage = TEXT("no response from AppLicenseChecker");
		Failed.CheckedAt = FDateTime::UtcNow();
		Complete(MoveTemp(Failed));
	}
}

void FOnlineEntitlementsONEstore::Reset()
{
	if (Pending.IsSet())
	{
		FONEstoreAppLicense Failed;
		Failed.Status = EONEstoreLicenseStatus::Error;
		Failed.bStrict = Pending->bStrict;
		Failed.ErrorCode = static_cast<int32>(EONEstoreResponseCode::PluginNotAvailable);
		Failed.ErrorMessage = TEXT("subsystem is shutting down");
		Failed.CheckedAt = FDateTime::UtcNow();
		Complete(MoveTemp(Failed));
	}
}

void FOnlineEntitlementsONEstore::Complete(FONEstoreAppLicense Result)
{
	LastLicense = Result;
	// The cached entitlement mirrors the last answer: only a grant is an entitlement. An error drops the
	// previous grant on purpose - a license gate must not keep passing on stale data; see GetCachedLicense().
	if (Result.IsGranted())
	{
		CachedEntitlement = ONEstore::BuildAppLicenseEntitlement(Result);
	}
	else
	{
		CachedEntitlement.Reset();
	}

	TArray<FLicenseCallback> Callbacks;
	if (Pending.IsSet())
	{
		Callbacks = MoveTemp(Pending->Callbacks);
		Pending.Reset();
	}
	for (FLicenseCallback& Callback : Callbacks)
	{
		if (Callback)
		{
			Callback(Result);
		}
	}
}

bool FOnlineEntitlementsONEstore::IsLocalUser(const FUniqueNetId& UserId) const
{
	FOnlineIdentityONEstorePtr Identity = Subsystem->GetIdentityONEstore();
	return UserId.IsValid() && Identity.IsValid() && UserId == *Identity->GetLocalUserId();
}

bool FOnlineEntitlementsONEstore::IsGrantFresh() const
{
	const float CacheSeconds = Subsystem->GetSettings().LicenseCacheSeconds;
	if (!LastLicense.IsGranted() || CacheSeconds <= 0.f)
	{
		return false;
	}
	return (FDateTime::UtcNow() - LastLicense.CheckedAt).GetTotalSeconds() < CacheSeconds;
}

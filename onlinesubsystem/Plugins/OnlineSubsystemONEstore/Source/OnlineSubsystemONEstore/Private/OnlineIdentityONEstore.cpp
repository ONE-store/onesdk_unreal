// Copyright One store Co., Ltd.

#include "OnlineIdentityONEstore.h"
#include "OnlineSubsystemONEstore.h"
#include "ONEstoreConnection.h"
#include "OnlineEntitlementsONEstore.h"
#include "ONEstoreCommerceTypes.h"
#include "ONEstoreOnlineTypes.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Guid.h"

// ---------------------------------------------------------------- FUserOnlineAccountONEstore

bool FUserOnlineAccountONEstore::GetUserAttribute(const FString& AttrName, FString& OutAttrValue) const
{
	if (AttrName == USER_ATTR_ID)
	{
		OutAttrValue = UserId->ToString();
		return true;
	}
	if (const FString* Value = Attributes.Find(AttrName))
	{
		OutAttrValue = *Value;
		return true;
	}
	return false;
}

bool FUserOnlineAccountONEstore::SetUserLocalAttribute(const FString& AttrName, const FString& InAttrValue)
{
	Attributes.Add(AttrName, InAttrValue);
	return true;
}

bool FUserOnlineAccountONEstore::SetUserAttribute(const FString& AttrName, const FString& AttrValue)
{
	Attributes.Add(AttrName, AttrValue);
	return true;
}

FString FUserOnlineAccountONEstore::GetGameUserId() const
{
	const FString* Value = Attributes.Find(GameUserIdAttribute());
	return Value ? *Value : FString();
}

// ---------------------------------------------------------------- FOnlineIdentityONEstore

FOnlineIdentityONEstore::FOnlineIdentityONEstore(FOnlineSubsystemONEstore* InSubsystem)
	: Subsystem(InSubsystem)
	, LocalUserId(FUniqueNetIdONEstore::Create(ResolveStableLoginId()))
	, LocalAccount(MakeShared<FUserOnlineAccountONEstore>(LocalUserId))
{
	check(Subsystem != nullptr);
	UE_LOG_ONLINE_IDENTITY(Log, TEXT("FOnlineIdentityONEstore: local user id %s"), *LocalUserId->ToDebugString());
}

FString FOnlineIdentityONEstore::ResolveStableLoginId()
{
	FString Id = FPlatformMisc::GetLoginId();
	if (!Id.IsEmpty())
	{
		return Id;
	}

	// Some devices expose no Android ID; keep a generated id in the user settings ini instead.
	static const TCHAR* Section = TEXT("OnlineSubsystemONEstore");
	static const TCHAR* Key = TEXT("LocalUserId");
	if (!GConfig->GetString(Section, Key, Id, GGameUserSettingsIni) || Id.IsEmpty())
	{
		Id = FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens);
		GConfig->SetString(Section, Key, *Id, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
	return Id;
}

void FOnlineIdentityONEstore::OnConnectionStateChanged()
{
	const ELoginStatus::Type NewStatus = GetLoginStatus(0);
	if (NewStatus != LastBroadcastStatus)
	{
		const ELoginStatus::Type OldStatus = LastBroadcastStatus;
		LastBroadcastStatus = NewStatus;
		TriggerOnLoginStatusChangedDelegates(0, OldStatus, NewStatus, *LocalUserId);
		TriggerOnLoginChangedDelegates(0);
	}
}

TSharedPtr<FUserOnlineAccount> FOnlineIdentityONEstore::GetUserAccount(const FUniqueNetId& UserId) const
{
	if (UserId == *LocalUserId)
	{
		return LocalAccount;
	}
	return nullptr;
}

TArray<TSharedPtr<FUserOnlineAccount>> FOnlineIdentityONEstore::GetAllUserAccounts() const
{
	TArray<TSharedPtr<FUserOnlineAccount>> Result;
	Result.Add(LocalAccount);
	return Result;
}

bool FOnlineIdentityONEstore::Login(int32 LocalUserNum, const FOnlineAccountCredentials& AccountCredentials)
{
	if (LocalUserNum != 0)
	{
		const FString Error(TEXT("ONE store supports a single local player"));
		Subsystem->ExecuteNextTick([this, LocalUserNum, Error]()
		{
			TriggerOnLoginCompleteDelegates(LocalUserNum, false, *FUniqueNetIdONEstore::EmptyId(), Error);
		});
		return false;
	}

	if (!AccountCredentials.Id.IsEmpty())
	{
		LocalAccount->SetGameUserId(AccountCredentials.Id);
	}

	if (GetLoginStatus(0) == ELoginStatus::LoggedIn)
	{
		Subsystem->ExecuteNextTick([this]()
		{
			TriggerOnLoginCompleteDelegates(0, true, *LocalUserId, FString());
		});
		return true;
	}

	if (bLoginInProgress)
	{
		return true;
	}
	bLoginInProgress = true;

	FONEstoreConnection& Connection = Subsystem->GetConnection();
	if (Connection.NeedsLogin() || Connection.NeedsUpdate())
	{
		// Explicit Login(): always run the ONE store UI.
		const int32 Code = static_cast<int32>(Connection.NeedsLogin() ? EONEstoreResponseCode::NeedLogin : EONEstoreResponseCode::NeedUpdate);
		Subsystem->ResolveLoginOrUpdate(Code, [this, Code](bool bConnected)
		{
			FinishLogin(bConnected, bConnected ? FString() : ONEstore::MakeErrorRaw(Code));
		});
		return true;
	}

	Connection.WhenConnected([this](int32 Code)
	{
		if (ONEstore::IsSuccess(Code))
		{
			FinishLogin(true, FString());
			return;
		}
		const EONEstoreResponseCode Response = static_cast<EONEstoreResponseCode>(Code);
		if (Response == EONEstoreResponseCode::NeedLogin || Response == EONEstoreResponseCode::NeedUpdate)
		{
			Subsystem->ResolveLoginOrUpdate(Code, [this, Code](bool bConnected)
			{
				FinishLogin(bConnected, bConnected ? FString() : ONEstore::MakeErrorRaw(Code));
			});
			return;
		}
		FinishLogin(false, ONEstore::MakeErrorRaw(Code));
	});
	return true;
}

void FOnlineIdentityONEstore::FinishLogin(bool bSuccess, const FString& Error)
{
	bLoginInProgress = false;
	UE_LOG_ONLINE_IDENTITY(Log, TEXT("FOnlineIdentityONEstore::Login -> %s %s"), bSuccess ? TEXT("success") : TEXT("failed"), *Error);
	TriggerOnLoginCompleteDelegates(0, bSuccess, *LocalUserId, Error);
	OnConnectionStateChanged();
}

bool FOnlineIdentityONEstore::Logout(int32 LocalUserNum)
{
	UE_LOG_ONLINE_IDENTITY(Log, TEXT("FOnlineIdentityONEstore::Logout is not supported by ONE store"));
	return false;
}

bool FOnlineIdentityONEstore::AutoLogin(int32 LocalUserNum)
{
	if (LocalUserNum != 0)
	{
		return false;
	}
	// Connect silently; never opens the login UI.
	Subsystem->GetConnection().WhenConnected([this](int32 Code)
	{
		const bool bSuccess = ONEstore::IsSuccess(Code);
		TriggerOnLoginCompleteDelegates(0, bSuccess, *LocalUserId, bSuccess ? FString() : ONEstore::MakeErrorRaw(Code));
		OnConnectionStateChanged();
	});
	return true;
}

FUniqueNetIdPtr FOnlineIdentityONEstore::GetUniquePlayerId(int32 LocalUserNum) const
{
	if (LocalUserNum == 0)
	{
		return LocalUserId;
	}
	return FUniqueNetIdONEstore::EmptyId();
}

FUniqueNetIdPtr FOnlineIdentityONEstore::CreateUniquePlayerId(uint8* Bytes, int32 Size)
{
	if (Bytes && Size > 0)
	{
		const FUTF8ToTCHAR Converter(reinterpret_cast<const ANSICHAR*>(Bytes), Size);
		FString Str(Converter.Length(), Converter.Get());
		if (!Str.IsEmpty())
		{
			return FUniqueNetIdONEstore::Create(Str);
		}
	}
	return nullptr;
}

FUniqueNetIdPtr FOnlineIdentityONEstore::CreateUniquePlayerId(const FString& Str)
{
	return FUniqueNetIdONEstore::Create(Str);
}

ELoginStatus::Type FOnlineIdentityONEstore::GetLoginStatus(int32 LocalUserNum) const
{
	if (LocalUserNum == 0 && Subsystem->GetConnection().IsConnected())
	{
		return ELoginStatus::LoggedIn;
	}
	return ELoginStatus::NotLoggedIn;
}

ELoginStatus::Type FOnlineIdentityONEstore::GetLoginStatus(const FUniqueNetId& UserId) const
{
	if (UserId.IsValid() && UserId == *LocalUserId)
	{
		return GetLoginStatus(0);
	}
	return ELoginStatus::NotLoggedIn;
}

FString FOnlineIdentityONEstore::GetPlayerNickname(int32 LocalUserNum) const
{
	return FString();
}

FString FOnlineIdentityONEstore::GetPlayerNickname(const FUniqueNetId& UserId) const
{
	return FString();
}

FString FOnlineIdentityONEstore::GetAuthToken(int32 LocalUserNum) const
{
	return FString();
}

void FOnlineIdentityONEstore::RevokeAuthToken(const FUniqueNetId& UserId, const FOnRevokeAuthTokenCompleteDelegate& Delegate)
{
	FUniqueNetIdRef UserIdRef(UserId.AsShared());
	Subsystem->ExecuteNextTick([UserIdRef, Delegate]()
	{
		Delegate.ExecuteIfBound(*UserIdRef, FOnlineError(FString(TEXT("RevokeAuthToken not supported"))));
	});
}

void FOnlineIdentityONEstore::GetUserPrivilege(const FUniqueNetId& UserId, EUserPrivileges::Type Privilege, const FOnGetUserPrivilegeCompleteDelegate& Delegate, EShowPrivilegeResolveUI ShowResolveUI)
{
	// CanPlay is where console subsystems check the title license; on ONE store it is the app license (ALC).
	// Everything else (online play, chat, UGC) is unrestricted.
	FOnlineEntitlementsONEstorePtr Entitlements = Subsystem->GetEntitlementsONEstore();
	if (Privilege == EUserPrivileges::CanPlay && Entitlements.IsValid() && Subsystem->GetSettings().bGateCanPlayOnLicense && UserId == *LocalUserId)
	{
		const FUniqueNetIdRef UserIdRef = UserId.AsShared();
		Entitlements->QueryAppLicense(Subsystem->GetSettings().bStrictLicenseCheck, /*bForceRefresh*/ false, [Delegate, UserIdRef, Privilege](const FONEstoreAppLicense& License)
		{
			Delegate.ExecuteIfBound(*UserIdRef, Privilege, ONEstore::PrivilegeResultsFromLicense(License));
		});
		return;
	}
	Delegate.ExecuteIfBound(UserId, Privilege, static_cast<uint32>(EPrivilegeResults::NoFailures));
}

FPlatformUserId FOnlineIdentityONEstore::GetPlatformUserIdFromUniqueNetId(const FUniqueNetId& NetId) const
{
	if (NetId == *LocalUserId)
	{
		return GetPlatformUserIdFromLocalUserNum(0);
	}
	return PLATFORMUSERID_NONE;
}

FString FOnlineIdentityONEstore::GetAuthType() const
{
	return TEXT("onestore");
}

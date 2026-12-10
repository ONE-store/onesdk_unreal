// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "Interfaces/OnlineIdentityInterface.h"
#include "OnlineSubsystemTypes.h"
#include "OnlineSubsystemONEstoreNames.h"
#include "OnlineSubsystemONEstorePackage.h"

class FOnlineSubsystemONEstore;

// from OnlineSubsystemTypes.h
TEMP_UNIQUENETIDSTRING_SUBCLASS(FUniqueNetIdONEstore, ONESTORE_SUBSYSTEM);

/**
 * The single local account. ONE store exposes no account id, so the net id is a stable per-device
 * value and stays constant for the whole process (ULocalPlayer bakes it into PlayerState at spawn).
 */
class FUserOnlineAccountONEstore : public FUserOnlineAccount
{
public:
	explicit FUserOnlineAccountONEstore(const FUniqueNetIdONEstoreRef& InUserId)
		: UserId(InUserId)
	{
	}

	static const TCHAR* GameUserIdAttribute() { return TEXT("GameUserId"); }

	//~ FOnlineUser
	virtual FUniqueNetIdRef GetUserId() const override { return UserId; }
	virtual FString GetRealName() const override { return FString(); }
	virtual FString GetDisplayName(const FString& Platform = FString()) const override { return FString(); }
	virtual bool GetUserAttribute(const FString& AttrName, FString& OutAttrValue) const override;
	virtual bool SetUserLocalAttribute(const FString& AttrName, const FString& InAttrValue) override;

	//~ FUserOnlineAccount
	virtual FString GetAccessToken() const override { return FString(); }
	virtual bool HasAccessTokenExpired(const FDateTime& Time) const override { return true; }
	virtual bool GetAuthAttribute(const FString& AttrName, FString& OutAttrValue) const override { return false; }
	virtual bool SetUserAttribute(const FString& AttrName, const FString& AttrValue) override;

	/** Hashed game user id passed to PurchaseFlowParams.setGameUserId() when a checkout has no AccountId. */
	void SetGameUserId(const FString& InGameUserId) { Attributes.Add(GameUserIdAttribute(), InGameUserId); }
	FString GetGameUserId() const;

private:
	FUniqueNetIdONEstoreRef UserId;
	TMap<FString, FString> Attributes;
};

/**
 * Identity for ONE store: one local player whose id is valid from construction (the stock IAP
 * Blueprint nodes require it). Login status mirrors the PurchaseClient connection; Login() runs the
 * ONE store login flow when the service reports RESULT_NEED_LOGIN.
 */
class FOnlineIdentityONEstore : public IOnlineIdentity
{
PACKAGE_SCOPE:

	explicit FOnlineIdentityONEstore(FOnlineSubsystemONEstore* InSubsystem);

	const FUniqueNetIdONEstoreRef& GetLocalUserId() const { return LocalUserId; }
	FString GetGameUserId() const { return LocalAccount->GetGameUserId(); }

	/** Broadcasts OnLoginStatusChanged / OnLoginChanged when the connection-derived status flips. */
	void OnConnectionStateChanged();

public:

	//~ Begin IOnlineIdentity Interface
	virtual TSharedPtr<FUserOnlineAccount> GetUserAccount(const FUniqueNetId& UserId) const override;
	virtual TArray<TSharedPtr<FUserOnlineAccount>> GetAllUserAccounts() const override;
	virtual bool Login(int32 LocalUserNum, const FOnlineAccountCredentials& AccountCredentials) override;
	virtual bool Logout(int32 LocalUserNum) override;
	virtual bool AutoLogin(int32 LocalUserNum) override;
	virtual FUniqueNetIdPtr GetUniquePlayerId(int32 LocalUserNum) const override;
	virtual FUniqueNetIdPtr CreateUniquePlayerId(uint8* Bytes, int32 Size) override;
	virtual FUniqueNetIdPtr CreateUniquePlayerId(const FString& Str) override;
	virtual ELoginStatus::Type GetLoginStatus(int32 LocalUserNum) const override;
	virtual ELoginStatus::Type GetLoginStatus(const FUniqueNetId& UserId) const override;
	virtual FString GetPlayerNickname(int32 LocalUserNum) const override;
	virtual FString GetPlayerNickname(const FUniqueNetId& UserId) const override;
	virtual FString GetAuthToken(int32 LocalUserNum) const override;
	virtual void RevokeAuthToken(const FUniqueNetId& UserId, const FOnRevokeAuthTokenCompleteDelegate& Delegate) override;
	virtual void GetUserPrivilege(const FUniqueNetId& UserId, EUserPrivileges::Type Privilege, const FOnGetUserPrivilegeCompleteDelegate& Delegate, EShowPrivilegeResolveUI ShowResolveUI = EShowPrivilegeResolveUI::Default) override;
	virtual FPlatformUserId GetPlatformUserIdFromUniqueNetId(const FUniqueNetId& NetId) const override;
	virtual FString GetAuthType() const override;
	//~ End IOnlineIdentity Interface

private:
	void FinishLogin(bool bSuccess, const FString& Error);
	static FString ResolveStableLoginId();

	FOnlineSubsystemONEstore* Subsystem;
	FUniqueNetIdONEstoreRef LocalUserId;
	TSharedRef<FUserOnlineAccountONEstore> LocalAccount;
	ELoginStatus::Type LastBroadcastStatus = ELoginStatus::NotLoggedIn;
	bool bLoginInProgress = false;

	static_assert(MAX_LOCAL_PLAYERS == 1, "FOnlineIdentityONEstore supports exactly one local player");
};

typedef TSharedPtr<FOnlineIdentityONEstore, ESPMode::ThreadSafe> FOnlineIdentityONEstorePtr;

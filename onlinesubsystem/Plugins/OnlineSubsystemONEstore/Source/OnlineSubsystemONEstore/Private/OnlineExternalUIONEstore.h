// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "OnlineDelegateMacros.h"
#include "Interfaces/OnlineExternalUIInterface.h"
#include "OnlineSubsystemONEstorePackage.h"

class FOnlineSubsystemONEstore;

/**
 * IOnlineExternalUI for ONE store: login UI (through Identity::Login) and the subscription
 * management screen (ShowStoreUI). Everything else is unsupported.
 */
class FOnlineExternalUIONEstore : public IOnlineExternalUI
{
public:
	explicit FOnlineExternalUIONEstore(FOnlineSubsystemONEstore* InSubsystem);

	//~ Begin IOnlineExternalUI Interface
	virtual bool ShowLoginUI(const int ControllerIndex, bool bShowOnlineOnly, bool bShowSkipButton, const FOnLoginUIClosedDelegate& Delegate = FOnLoginUIClosedDelegate()) override;
	virtual bool ShowAccountCreationUI(const int ControllerIndex, const FOnAccountCreationUIClosedDelegate& Delegate = FOnAccountCreationUIClosedDelegate()) override { return false; }
	virtual bool ShowFriendsUI(int32 LocalUserNum) override { return false; }
	virtual bool ShowInviteUI(int32 LocalUserNum, FName SessionName) override { return false; }
	virtual bool ShowAchievementsUI(int32 LocalUserNum) override { return false; }
	virtual bool ShowLeaderboardUI(const FString& LeaderboardName) override { return false; }
	virtual bool ShowWebURL(const FString& Url, const FShowWebUrlParams& ShowParams, const FOnShowWebUrlClosedDelegate& Delegate = FOnShowWebUrlClosedDelegate()) override;
	virtual bool CloseWebURL() override { return false; }
	virtual bool ShowProfileUI(const FUniqueNetId& Requestor, const FUniqueNetId& Requestee, const FOnProfileUIClosedDelegate& Delegate = FOnProfileUIClosedDelegate()) override { return false; }
	virtual bool ShowAccountUpgradeUI(const FUniqueNetId& UniqueId) override { return false; }
	virtual bool ShowStoreUI(int32 LocalUserNum, const FShowStoreParams& ShowParams, const FOnShowStoreUIClosedDelegate& Delegate = FOnShowStoreUIClosedDelegate()) override;
	virtual bool ShowSendMessageUI(int32 LocalUserNum, const FShowSendMessageParams& ShowParams, const FOnShowSendMessageUIClosedDelegate& Delegate = FOnShowSendMessageUIClosedDelegate()) override { return false; }
	//~ End IOnlineExternalUI Interface

private:
	FOnlineSubsystemONEstore* Subsystem;
};

typedef TSharedPtr<FOnlineExternalUIONEstore, ESPMode::ThreadSafe> FOnlineExternalUIONEstorePtr;

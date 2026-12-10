// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "OnlineSubsystem.h"
#include "OnlineSubsystemImpl.h"
#include "Interfaces/OnlineExternalUIInterface.h"
#include "Templates/UniquePtr.h"
#include "IONEstoreCommerceExtensions.h"
#include "ONEstoreOnlineTypes.h"
#include "ONEstoreRuntimeSettings.h"
#include "OnlineSubsystemONEstoreNames.h"
#include "OnlineSubsystemONEstorePackage.h"

class FOnlineIdentityONEstore;
class FOnlineStoreONEstoreV2;
class FOnlinePurchaseONEstore;
class FOnlineExternalUIONEstore;
class FONEstoreConnection;
class FOnlineEntitlementsONEstore;

typedef TSharedPtr<FOnlineIdentityONEstore, ESPMode::ThreadSafe> FOnlineIdentityONEstorePtr;
typedef TSharedPtr<FOnlineStoreONEstoreV2, ESPMode::ThreadSafe> FOnlineStoreONEstoreV2Ptr;
typedef TSharedPtr<FOnlinePurchaseONEstore, ESPMode::ThreadSafe> FOnlinePurchaseONEstorePtr;
typedef TSharedPtr<FOnlineExternalUIONEstore, ESPMode::ThreadSafe> FOnlineExternalUIONEstorePtr;
typedef TSharedPtr<FOnlineEntitlementsONEstore, ESPMode::ThreadSafe> FOnlineEntitlementsONEstorePtr;

/**
 * Online subsystem for ONE store in-app purchase.
 *
 * Owns the four interfaces, the connection state machine and request bookkeeping for ONE store flows.
 * Also implements IONEstoreCommerceExtensions (registered as a modular feature) for features that the
 * Online Subsystem interfaces do not model.
 */
class ONLINESUBSYSTEMONESTORE_API FOnlineSubsystemONEstore
	: public FOnlineSubsystemImpl
	, public IONEstoreCommerceExtensions
{
public:
	virtual ~FOnlineSubsystemONEstore();

	//~ Begin IOnlineSubsystem Interface
	virtual IOnlineSessionPtr GetSessionInterface() const override { return nullptr; }
	virtual IOnlineFriendsPtr GetFriendsInterface() const override { return nullptr; }
	virtual IOnlinePartyPtr GetPartyInterface() const override { return nullptr; }
	virtual IOnlineGroupsPtr GetGroupsInterface() const override { return nullptr; }
	virtual IOnlineSharedCloudPtr GetSharedCloudInterface() const override { return nullptr; }
	virtual IOnlineUserCloudPtr GetUserCloudInterface() const override { return nullptr; }
	virtual IOnlineLeaderboardsPtr GetLeaderboardsInterface() const override { return nullptr; }
	virtual IOnlineVoicePtr GetVoiceInterface() const override { return nullptr; }
	virtual IOnlineExternalUIPtr GetExternalUIInterface() const override;
	virtual IOnlineTimePtr GetTimeInterface() const override { return nullptr; }
	virtual IOnlineIdentityPtr GetIdentityInterface() const override;
	virtual IOnlineTitleFilePtr GetTitleFileInterface() const override { return nullptr; }
	virtual IOnlineEntitlementsPtr GetEntitlementsInterface() const override;
	virtual IOnlineStoreV2Ptr GetStoreV2Interface() const override;
	virtual IOnlinePurchasePtr GetPurchaseInterface() const override;
	virtual IOnlineEventsPtr GetEventsInterface() const override { return nullptr; }
	virtual IOnlineMessagePtr GetMessageInterface() const override { return nullptr; }
	virtual IOnlineSharingPtr GetSharingInterface() const override { return nullptr; }
	virtual IOnlineUserPtr GetUserInterface() const override { return nullptr; }
	virtual IOnlineAchievementsPtr GetAchievementsInterface() const override { return nullptr; }
	virtual IOnlinePresencePtr GetPresenceInterface() const override { return nullptr; }
	virtual IOnlineChatPtr GetChatInterface() const override { return nullptr; }
	virtual IOnlineStatsPtr GetStatsInterface() const override { return nullptr; }
	virtual IOnlineTurnBasedPtr GetTurnBasedInterface() const override { return nullptr; }
	virtual IOnlineTournamentPtr GetTournamentInterface() const override { return nullptr; }

	virtual class UObject* GetNamedInterface(FName InterfaceName) override { return nullptr; }
	virtual void SetNamedInterface(FName InterfaceName, class UObject* NewInterface) override {}
	virtual bool IsDedicated() const override { return false; }
	virtual bool IsServer() const override { return true; }
	virtual void SetForceDedicated(bool bForce) override {}
	virtual bool IsLocalPlayer(const FUniqueNetId& UniqueId) const override { return true; }

	virtual bool Init() override;
	virtual bool Shutdown() override;
	virtual FString GetAppId() const override;
	virtual bool Exec(class UWorld* InWorld, const TCHAR* Cmd, FOutputDevice& Ar) override;
	virtual bool IsEnabled() const override;
	virtual FText GetOnlineServiceName() const override;
	//~ End IOnlineSubsystem Interface

	virtual bool Tick(float DeltaTime) override;

	//~ Begin IONEstoreCommerceExtensions Interface
	virtual bool IsReady() const override;
	virtual EONEstoreStoreType GetStoreType() const override;
	virtual FString GetCachedStoreCode() const override { return CachedStoreCode; }
	virtual void QueryStoreInfo(const FOnONEstoreStoreInfoComplete& Delegate) override;
	virtual bool LaunchManageSubscription(const FString& PurchaseToken) override;
	virtual void LaunchUpdateOrInstall(const FOnONEstoreFlowComplete& Delegate) override;
	virtual void ManageRecurringProduct(const FString& PurchaseToken, EONEstoreRecurringAction Action, const FOnONEstoreRecurringComplete& Delegate) override;
	virtual bool IsAppLicenseCheckEnabled() const override { return EntitlementsInterface.IsValid(); }
	virtual FONEstoreAppLicense GetCachedAppLicense() const override;
	virtual void QueryAppLicense(bool bStrict, bool bForceRefresh, const FOnONEstoreAppLicenseComplete& Delegate) override;
	virtual void SetLogLevel(EONEstoreLogLevel Level) override;
	virtual FOnONEstoreFinalizeComplete& OnFinalizeComplete() override { return FinalizeCompleteDelegate; }
	//~ End IONEstoreCommerceExtensions Interface

PACKAGE_SCOPE:

	FOnlineSubsystemONEstore() = delete;
	explicit FOnlineSubsystemONEstore(FName InInstanceName);

	FONEstoreConnection& GetConnection() const { return *Connection; }
	int32 AllocateRequestId() { return NextRequestId++; }

	/** Settings captured in Init() from GEngineIni (GetDefault<> is not usable that early). */
	const FONEstoreSettingsSnapshot& GetSettings() const { return Settings; }

	FOnlineIdentityONEstorePtr GetIdentityONEstore() const { return IdentityInterface; }
	FOnlineStoreONEstoreV2Ptr GetStoreONEstore() const { return StoreV2Interface; }
	FOnlinePurchaseONEstorePtr GetPurchaseONEstore() const { return PurchaseInterface; }
	FOnlineExternalUIONEstorePtr GetExternalUIONEstore() const { return ExternalUIInterface; }
	/** nullptr unless the app license check is enabled and packaged. */
	FOnlineEntitlementsONEstorePtr GetEntitlementsONEstore() const { return EntitlementsInterface; }

	/** PurchaseClient.launchLoginFlowAsync(). Used by Identity::Login and the auto-resolve path. */
	void LaunchLoginFlow(const FOnONEstoreFlowComplete& Delegate);

	/**
	 * Launch the login (10) or update/install (11) flow, reconnect and report whether the service is
	 * connected afterwards. Any other code resolves to false immediately.
	 */
	void ResolveLoginOrUpdate(int32 Code, TFunction<void(bool /*bConnected*/)> OnResolved);

	/** IOnlineExternalUI::ShowStoreUI has no close callback from the SDK; fire this on the next app reactivation. */
	void SetPendingStoreUIClosedDelegate(const FOnShowStoreUIClosedDelegate& Delegate);

	// --- native callbacks, already marshalled to the game thread by FONEstoreJavaBridge::Dispatch
	void HandleSetupFinished(int32 Code, const FString& Message);
	void HandleServiceDisconnected();
	void HandleStoreInfoResponse(int32 RequestId, int32 Code, const FString& Message, const FString& StoreCode);
	void HandleFlowResponse(EONEstoreFlowKind Kind, int32 RequestId, int32 Code, const FString& Message);
	void HandleRecurringResponse(int32 RequestId, int32 Code, const FString& Message, const FString& PurchaseToken, EONEstoreRecurringAction Action);
	void HandleLicenseResult(int32 RequestId, EONEstoreLicenseStatus Status, int32 ErrorCode, const FString& License, const FString& Signature, const FString& Message, const FString& PackageName);

	// --- connection events
	void OnConnectionStateChanged();
	void OnConnected();

private:
	void OnApplicationReactivated();

	TUniquePtr<FONEstoreConnection> Connection;
	FONEstoreSettingsSnapshot Settings;

	FOnlineIdentityONEstorePtr IdentityInterface;
	FOnlineStoreONEstoreV2Ptr StoreV2Interface;
	FOnlinePurchaseONEstorePtr PurchaseInterface;
	FOnlineExternalUIONEstorePtr ExternalUIInterface;
	FOnlineEntitlementsONEstorePtr EntitlementsInterface;

	FDelegateHandle ReactivatedHandle;
	int32 NextRequestId = 1;
	FString CachedStoreCode;
	bool bInitialized = false;
	FOnONEstoreFinalizeComplete FinalizeCompleteDelegate;

	TMap<int32, FOnONEstoreStoreInfoComplete> PendingStoreInfo;
	TMap<int32, FOnONEstoreFlowComplete> PendingFlows;
	TMap<int32, FOnONEstoreRecurringComplete> PendingRecurring;
	TOptional<FOnShowStoreUIClosedDelegate> PendingStoreUIClosed;
};

typedef TSharedPtr<FOnlineSubsystemONEstore, ESPMode::ThreadSafe> FOnlineSubsystemONEstorePtr;

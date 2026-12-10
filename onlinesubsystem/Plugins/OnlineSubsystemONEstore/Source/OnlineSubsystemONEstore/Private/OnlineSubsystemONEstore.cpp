// Copyright One store Co., Ltd.

#include "OnlineSubsystemONEstore.h"
#include "OnlineIdentityONEstore.h"
#include "OnlineStoreONEstore.h"
#include "OnlinePurchaseONEstore.h"
#include "OnlineExternalUIONEstore.h"
#include "OnlineEntitlementsONEstore.h"
#include "ONEstoreConnection.h"
#include "ONEstoreJavaBridge.h"
#include "ONEstoreRuntimeSettings.h"
#include "Features/IModularFeatures.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/CoreDelegates.h"
#include "Misc/Parse.h"
#include "Stats/Stats.h"

#define LOCTEXT_NAMESPACE "OnlineSubsystemONEstore"

FOnlineSubsystemONEstore::FOnlineSubsystemONEstore(FName InInstanceName)
	: FOnlineSubsystemImpl(ONESTORE_SUBSYSTEM, InInstanceName)
{
}

FOnlineSubsystemONEstore::~FOnlineSubsystemONEstore()
{
}

IOnlineExternalUIPtr FOnlineSubsystemONEstore::GetExternalUIInterface() const
{
	return ExternalUIInterface;
}

IOnlineIdentityPtr FOnlineSubsystemONEstore::GetIdentityInterface() const
{
	return IdentityInterface;
}

IOnlineStoreV2Ptr FOnlineSubsystemONEstore::GetStoreV2Interface() const
{
	return StoreV2Interface;
}

IOnlinePurchasePtr FOnlineSubsystemONEstore::GetPurchaseInterface() const
{
	return PurchaseInterface;
}

IOnlineEntitlementsPtr FOnlineSubsystemONEstore::GetEntitlementsInterface() const
{
	// nullptr unless bEnableAppLicenseCheck was on at package time and the Java helper is bound.
	return EntitlementsInterface;
}

// -------------------------------------------------------------------- lifecycle

bool FOnlineSubsystemONEstore::Init()
{
	UE_LOG_ONLINE(Log, TEXT("FOnlineSubsystemONEstore::Init"));

	// GetDefault<UONEstoreRuntimeSettings>() is not available yet: subsystems are created during module startup.
	Settings = FONEstoreSettingsSnapshot::Load();
	FONEstoreJavaBridge& Bridge = FONEstoreJavaBridge::Get();

	if (!Bridge.Init())
	{
		UE_LOG_ONLINE(Error, TEXT("ONEstore: Java bridge is not available; the subsystem will not start"));
		return false;
	}

	Connection = MakeUnique<FONEstoreConnection>(*this);

	IdentityInterface = MakeShareable(new FOnlineIdentityONEstore(this));
	ExternalUIInterface = MakeShareable(new FOnlineExternalUIONEstore(this));
	StoreV2Interface = MakeShareable(new FOnlineStoreONEstoreV2(this));
	PurchaseInterface = MakeShareable(new FOnlinePurchaseONEstore(this));

	if (Settings.bEnableAppLicenseCheck)
	{
		if (Bridge.InitLicense())
		{
			EntitlementsInterface = MakeShareable(new FOnlineEntitlementsONEstore(this));
		}
		else
		{
			UE_LOG_ONLINE(Warning, TEXT("ONEstore: bEnableAppLicenseCheck is set but the license helper is not in this APK; IOnlineEntitlements stays unavailable"));
		}
	}

	Bridge.SetDispatchTarget(this);

	int32 LogPriority = -1;
#if !UE_BUILD_SHIPPING
	LogPriority = ONEstore::LogLevelToAndroidPriority(Settings.LogLevel);
#endif
	if (Settings.LicenseKey.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("ONEstore: LicenseKey is empty; the SDK will not verify purchase signatures locally. Verify receipts on your server."));
	}
	if (!Bridge.Initialize(Settings.LicenseKey, LogPriority, Settings.bIncludeAutoProducts))
	{
		UE_LOG_ONLINE(Warning, TEXT("ONEstore: ONEstoreStoreHelper.initialize() could not be invoked"));
	}
	if (EntitlementsInterface.IsValid() && !Bridge.InitializeLicense(Settings.LicenseKey))
	{
		UE_LOG_ONLINE(Warning, TEXT("ONEstore: ONEstoreLicenseHelper.initialize() could not be invoked"));
	}

	bInitialized = true;
	Connection->RequestConnect();

	ReactivatedHandle = FCoreDelegates::ApplicationHasReactivatedDelegate.AddRaw(this, &FOnlineSubsystemONEstore::OnApplicationReactivated);
	IModularFeatures::Get().RegisterModularFeature(IONEstoreCommerceExtensions::GetModularFeatureName(), this);

	return true;
}

bool FOnlineSubsystemONEstore::Shutdown()
{
	UE_LOG_ONLINE(Log, TEXT("FOnlineSubsystemONEstore::Shutdown"));

	if (bInitialized)
	{
		IModularFeatures::Get().UnregisterModularFeature(IONEstoreCommerceExtensions::GetModularFeatureName(), this);
	}
	if (ReactivatedHandle.IsValid())
	{
		FCoreDelegates::ApplicationHasReactivatedDelegate.Remove(ReactivatedHandle);
		ReactivatedHandle.Reset();
	}

	// Stop accepting Java callbacks before anything else is torn down.
	FONEstoreJavaBridge::Get().ClearDispatchTarget();

	if (Connection)
	{
		Connection->Reset();
	}
	if (EntitlementsInterface)
	{
		EntitlementsInterface->Reset();
		FONEstoreJavaBridge::Get().DestroyLicenseChecker();
	}
	if (bInitialized)
	{
		FONEstoreJavaBridge::Get().EndConnection();
	}

	PendingStoreInfo.Empty();
	PendingFlows.Empty();
	PendingRecurring.Empty();
	PendingStoreUIClosed.Reset();

	FOnlineSubsystemImpl::Shutdown();

#define DESTRUCT_INTERFACE(Interface) \
	if (Interface.IsValid()) \
	{ \
		ensure(Interface.IsUnique()); \
		Interface = nullptr; \
	}

	DESTRUCT_INTERFACE(EntitlementsInterface);
	DESTRUCT_INTERFACE(PurchaseInterface);
	DESTRUCT_INTERFACE(StoreV2Interface);
	DESTRUCT_INTERFACE(ExternalUIInterface);
	DESTRUCT_INTERFACE(IdentityInterface);
#undef DESTRUCT_INTERFACE

	Connection.Reset();
	bInitialized = false;
	return true;
}

bool FOnlineSubsystemONEstore::Tick(float DeltaTime)
{
	QUICK_SCOPE_CYCLE_COUNTER(STAT_FOnlineSubsystemONEstore_Tick);

	if (!FOnlineSubsystemImpl::Tick(DeltaTime))
	{
		return false;
	}

	if (Connection)
	{
		Connection->Tick(DeltaTime);
	}
	if (PurchaseInterface)
	{
		PurchaseInterface->Tick(DeltaTime);
	}
	if (EntitlementsInterface)
	{
		EntitlementsInterface->Tick(DeltaTime);
	}
	return true;
}

FString FOnlineSubsystemONEstore::GetAppId() const
{
	FString PackageName;
	GConfig->GetString(TEXT("/Script/AndroidRuntimeSettings.AndroidRuntimeSettings"), TEXT("PackageName"), PackageName, GEngineIni);
	return PackageName;
}

bool FOnlineSubsystemONEstore::Exec(UWorld* InWorld, const TCHAR* Cmd, FOutputDevice& Ar)
{
	if (FParse::Command(&Cmd, TEXT("ONESTORE")))
	{
		if (FParse::Command(&Cmd, TEXT("STATUS")))
		{
			Ar.Logf(TEXT("ONEstore: connection=%d needLogin=%d needUpdate=%d storeCode=%s storeType=%d"),
				Connection ? static_cast<int32>(Connection->GetState()) : -1,
				Connection && Connection->NeedsLogin() ? 1 : 0,
				Connection && Connection->NeedsUpdate() ? 1 : 0,
				*CachedStoreCode,
				static_cast<int32>(GetStoreType()));
			return true;
		}
		if (FParse::Command(&Cmd, TEXT("STOREINFO")))
		{
			QueryStoreInfo(FOnONEstoreStoreInfoComplete::CreateLambda([](int32 Code, const FString& Message, const FString& StoreCode)
			{
				UE_LOG_ONLINE(Display, TEXT("ONESTORE STOREINFO -> %s %s storeCode=%s"), *ONEstore::DescribeResponseCode(Code), *Message, *StoreCode);
			}));
			return true;
		}
		if (FParse::Command(&Cmd, TEXT("STORETYPE")))
		{
			Ar.Logf(TEXT("ONEstore: storeType=%d"), static_cast<int32>(GetStoreType()));
			return true;
		}
		if (FParse::Command(&Cmd, TEXT("RECONNECT")))
		{
			if (Connection)
			{
				Connection->RequestConnect();
			}
			return true;
		}
		if (FParse::Command(&Cmd, TEXT("LOGLEVEL")))
		{
			const int32 Level = FMath::Clamp(FCString::Atoi(Cmd), 0, 4);
			SetLogLevel(static_cast<EONEstoreLogLevel>(Level));
			return true;
		}
		if (FParse::Command(&Cmd, TEXT("DUMPRECEIPTS")))
		{
			if (PurchaseInterface)
			{
				PurchaseInterface->DumpReceipts(Ar);
			}
			return true;
		}
		if (FParse::Command(&Cmd, TEXT("LOGIN")))
		{
			if (IdentityInterface)
			{
				IdentityInterface->Login(0, FOnlineAccountCredentials());
			}
			return true;
		}
		if (FParse::Command(&Cmd, TEXT("LICENSE")))
		{
			const bool bStrict = FParse::Command(&Cmd, TEXT("STRICT"));
			QueryAppLicense(bStrict, /*bForceRefresh*/ true, FOnONEstoreAppLicenseComplete::CreateLambda([](const FONEstoreAppLicense& License)
			{
				UE_LOG_ONLINE(Display, TEXT("ONESTORE LICENSE -> %s"), *License.ToDebugString());
			}));
			return true;
		}
		Ar.Logf(TEXT("ONESTORE commands: STATUS | STOREINFO | STORETYPE | RECONNECT | LOGLEVEL <0-4> | DUMPRECEIPTS | LOGIN | LICENSE [STRICT]"));
		return true;
	}

	return FOnlineSubsystemImpl::Exec(InWorld, Cmd, Ar);
}

bool FOnlineSubsystemONEstore::IsEnabled() const
{
	// [OnlineSubsystemONEstore] bEnabled in the platform ini (written by Apply Store; false for Google Play builds)
	return FOnlineSubsystemImpl::IsEnabled();
}

FText FOnlineSubsystemONEstore::GetOnlineServiceName() const
{
	return LOCTEXT("OnlineServiceName", "ONE store");
}

// -------------------------------------------------------------------- IONEstoreCommerceExtensions

bool FOnlineSubsystemONEstore::IsReady() const
{
	return Connection.IsValid() && Connection->IsConnected();
}

EONEstoreStoreType FOnlineSubsystemONEstore::GetStoreType() const
{
	return ONEstore::StoreTypeFromInt(FONEstoreJavaBridge::Get().GetStoreType());
}

void FOnlineSubsystemONEstore::QueryStoreInfo(const FOnONEstoreStoreInfoComplete& Delegate)
{
	if (!Connection)
	{
		ExecuteNextTick([Delegate]()
		{
			Delegate.ExecuteIfBound(static_cast<int32>(EONEstoreResponseCode::PluginNotAvailable), TEXT("Subsystem is not initialized"), FString());
		});
		return;
	}

	Connection->WhenConnected([this, Delegate](int32 Code)
	{
		if (!ONEstore::IsSuccess(Code))
		{
			Delegate.ExecuteIfBound(Code, ONEstore::DescribeResponseCode(Code), FString());
			return;
		}
		const int32 RequestId = AllocateRequestId();
		PendingStoreInfo.Add(RequestId, Delegate);
		if (!FONEstoreJavaBridge::Get().GetStoreInfo(RequestId))
		{
			PendingStoreInfo.Remove(RequestId);
			Delegate.ExecuteIfBound(static_cast<int32>(EONEstoreResponseCode::PluginLaunchFailed), TEXT("getStoreInfo could not be invoked"), FString());
		}
	});
}

bool FOnlineSubsystemONEstore::LaunchManageSubscription(const FString& PurchaseToken)
{
	if (!Connection)
	{
		return false;
	}
	Connection->WhenConnected([PurchaseToken](int32 Code)
	{
		if (ONEstore::IsSuccess(Code))
		{
			FONEstoreJavaBridge::Get().LaunchManageSubscription(PurchaseToken);
		}
		else
		{
			UE_LOG_ONLINE(Warning, TEXT("ONEstore: LaunchManageSubscription skipped, not connected (%s)"), *ONEstore::DescribeResponseCode(Code));
		}
	});
	return true;
}

void FOnlineSubsystemONEstore::LaunchUpdateOrInstall(const FOnONEstoreFlowComplete& Delegate)
{
	const int32 RequestId = AllocateRequestId();
	PendingFlows.Add(RequestId, Delegate);
	if (!FONEstoreJavaBridge::Get().LaunchUpdateOrInstall(RequestId))
	{
		PendingFlows.Remove(RequestId);
		ExecuteNextTick([Delegate]()
		{
			Delegate.ExecuteIfBound(static_cast<int32>(EONEstoreResponseCode::PluginLaunchFailed), TEXT("launchUpdateOrInstallFlow could not be invoked"));
		});
	}
}

void FOnlineSubsystemONEstore::LaunchLoginFlow(const FOnONEstoreFlowComplete& Delegate)
{
	const int32 RequestId = AllocateRequestId();
	PendingFlows.Add(RequestId, Delegate);
	if (!FONEstoreJavaBridge::Get().LaunchLoginFlow(RequestId))
	{
		PendingFlows.Remove(RequestId);
		ExecuteNextTick([Delegate]()
		{
			Delegate.ExecuteIfBound(static_cast<int32>(EONEstoreResponseCode::PluginLaunchFailed), TEXT("launchLoginFlowAsync could not be invoked"));
		});
	}
}

void FOnlineSubsystemONEstore::ManageRecurringProduct(const FString& PurchaseToken, EONEstoreRecurringAction Action, const FOnONEstoreRecurringComplete& Delegate)
{
	if (!Connection)
	{
		ExecuteNextTick([Delegate, PurchaseToken, Action]()
		{
			Delegate.ExecuteIfBound(static_cast<int32>(EONEstoreResponseCode::PluginNotAvailable), TEXT("Subsystem is not initialized"), PurchaseToken, Action);
		});
		return;
	}

	Connection->WhenConnected([this, PurchaseToken, Action, Delegate](int32 Code)
	{
		if (!ONEstore::IsSuccess(Code))
		{
			Delegate.ExecuteIfBound(Code, ONEstore::DescribeResponseCode(Code), PurchaseToken, Action);
			return;
		}
		const int32 RequestId = AllocateRequestId();
		PendingRecurring.Add(RequestId, Delegate);
		if (!FONEstoreJavaBridge::Get().ManageRecurringProduct(RequestId, PurchaseToken, Action))
		{
			PendingRecurring.Remove(RequestId);
			Delegate.ExecuteIfBound(static_cast<int32>(EONEstoreResponseCode::PluginLaunchFailed), TEXT("manageRecurringProductAsync could not be invoked"), PurchaseToken, Action);
		}
	});
}

FONEstoreAppLicense FOnlineSubsystemONEstore::GetCachedAppLicense() const
{
	return EntitlementsInterface.IsValid() ? EntitlementsInterface->GetCachedLicense() : FONEstoreAppLicense();
}

void FOnlineSubsystemONEstore::QueryAppLicense(bool bStrict, bool bForceRefresh, const FOnONEstoreAppLicenseComplete& Delegate)
{
	if (!EntitlementsInterface.IsValid())
	{
		FONEstoreAppLicense Disabled;
		Disabled.Status = EONEstoreLicenseStatus::Error;
		Disabled.ErrorCode = static_cast<int32>(EONEstoreResponseCode::PluginLicenseDisabled);
		Disabled.ErrorMessage = TEXT("app license check is disabled or was not packaged");
		ExecuteNextTick([Delegate, Disabled]()
		{
			Delegate.ExecuteIfBound(Disabled);
		});
		return;
	}
	EntitlementsInterface->QueryAppLicense(bStrict, bForceRefresh, [Delegate](const FONEstoreAppLicense& License)
	{
		Delegate.ExecuteIfBound(License);
	});
}

void FOnlineSubsystemONEstore::SetLogLevel(EONEstoreLogLevel Level)
{
	FONEstoreJavaBridge::Get().SetLogLevel(ONEstore::LogLevelToAndroidPriority(Level));
}

// -------------------------------------------------------------------- flows

void FOnlineSubsystemONEstore::ResolveLoginOrUpdate(int32 Code, TFunction<void(bool)> OnResolved)
{
	const EONEstoreResponseCode Response = static_cast<EONEstoreResponseCode>(Code);
	if (Response != EONEstoreResponseCode::NeedLogin && Response != EONEstoreResponseCode::NeedUpdate)
	{
		ExecuteNextTick([OnResolved]()
		{
			OnResolved(false);
		});
		return;
	}

	UE_LOG_ONLINE(Log, TEXT("ONEstore: resolving %s through the ONE store UI"), *ONEstore::DescribeResponseCode(Code));

	FOnONEstoreFlowComplete AfterFlow = FOnONEstoreFlowComplete::CreateLambda([this, OnResolved, Response](int32 FlowCode, const FString& FlowMessage)
	{
		if (!ONEstore::IsSuccess(FlowCode))
		{
			UE_LOG_ONLINE(Warning, TEXT("ONEstore: %s flow failed: %s %s"),
				Response == EONEstoreResponseCode::NeedLogin ? TEXT("login") : TEXT("update"), *ONEstore::DescribeResponseCode(FlowCode), *FlowMessage);
			OnResolved(false);
			return;
		}
		// Logged in / service updated: (re)connect, then report.
		Connection->WhenConnected([OnResolved](int32 ConnectCode)
		{
			OnResolved(ONEstore::IsSuccess(ConnectCode));
		});
	});

	if (Response == EONEstoreResponseCode::NeedLogin)
	{
		LaunchLoginFlow(AfterFlow);
	}
	else
	{
		LaunchUpdateOrInstall(AfterFlow);
	}
}

void FOnlineSubsystemONEstore::SetPendingStoreUIClosedDelegate(const FOnShowStoreUIClosedDelegate& Delegate)
{
	PendingStoreUIClosed = Delegate;
}

// -------------------------------------------------------------------- native callbacks (game thread)

void FOnlineSubsystemONEstore::HandleSetupFinished(int32 Code, const FString& Message)
{
	if (Connection)
	{
		Connection->OnSetupFinished(Code, Message);
	}
}

void FOnlineSubsystemONEstore::HandleServiceDisconnected()
{
	if (Connection)
	{
		Connection->OnServiceDisconnected();
	}
}

void FOnlineSubsystemONEstore::HandleStoreInfoResponse(int32 RequestId, int32 Code, const FString& Message, const FString& StoreCode)
{
	if (ONEstore::IsSuccess(Code) && !StoreCode.IsEmpty())
	{
		CachedStoreCode = StoreCode;
	}
	FOnONEstoreStoreInfoComplete Delegate;
	if (PendingStoreInfo.RemoveAndCopyValue(RequestId, Delegate))
	{
		Delegate.ExecuteIfBound(Code, Message, StoreCode);
	}
}

void FOnlineSubsystemONEstore::HandleFlowResponse(EONEstoreFlowKind /*Kind*/, int32 RequestId, int32 Code, const FString& Message)
{
	FOnONEstoreFlowComplete Delegate;
	if (PendingFlows.RemoveAndCopyValue(RequestId, Delegate))
	{
		Delegate.ExecuteIfBound(Code, Message);
	}
	else
	{
		UE_LOG_ONLINE(Verbose, TEXT("ONEstore: flow response for unknown request %d"), RequestId);
	}
}

void FOnlineSubsystemONEstore::HandleLicenseResult(int32 RequestId, EONEstoreLicenseStatus Status, int32 ErrorCode, const FString& License, const FString& Signature, const FString& Message, const FString& PackageName)
{
	if (EntitlementsInterface.IsValid())
	{
		EntitlementsInterface->HandleLicenseResult(RequestId, Status, ErrorCode, License, Signature, Message, PackageName);
	}
}

void FOnlineSubsystemONEstore::HandleRecurringResponse(int32 RequestId, int32 Code, const FString& Message, const FString& PurchaseToken, EONEstoreRecurringAction Action)
{
	FOnONEstoreRecurringComplete Delegate;
	if (PendingRecurring.RemoveAndCopyValue(RequestId, Delegate))
	{
		Delegate.ExecuteIfBound(Code, Message, PurchaseToken, Action);
	}
}

// -------------------------------------------------------------------- connection events

void FOnlineSubsystemONEstore::OnConnectionStateChanged()
{
	if (IdentityInterface)
	{
		IdentityInterface->OnConnectionStateChanged();
	}
}

void FOnlineSubsystemONEstore::OnConnected()
{
	if (Settings.bQueryStoreInfoOnConnect && CachedStoreCode.IsEmpty())
	{
		QueryStoreInfo(FOnONEstoreStoreInfoComplete::CreateLambda([](int32 Code, const FString& Message, const FString& StoreCode)
		{
			UE_LOG_ONLINE(Log, TEXT("ONEstore: storeInfo %s storeCode=%s"), *ONEstore::DescribeResponseCode(Code), *StoreCode);
		}));
	}
}

void FOnlineSubsystemONEstore::OnApplicationReactivated()
{
	if (!bInitialized || !Connection)
	{
		return;
	}

	if (PendingStoreUIClosed.IsSet())
	{
		FOnShowStoreUIClosedDelegate Delegate = PendingStoreUIClosed.GetValue();
		PendingStoreUIClosed.Reset();
		Delegate.ExecuteIfBound(false);
	}

	if (Connection->GetState() == FONEstoreConnection::EState::Disconnected && !Connection->NeedsLogin() && !Connection->NeedsUpdate())
	{
		Connection->RequestConnect();
	}

	if (Settings.bQueryReceiptsOnResume && PurchaseInterface && !PurchaseInterface->HasCheckoutInProgress())
	{
		PurchaseInterface->QueryReceiptsInternal();
	}
}

#undef LOCTEXT_NAMESPACE

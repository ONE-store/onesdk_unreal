// Copyright One store Co., Ltd.

#include "OnlineSubsystemONEstoreModule.h"
#include "OnlineSubsystemONEstore.h"
#include "OnlineSubsystemModule.h"
#include "Modules/ModuleManager.h"

IMPLEMENT_MODULE(FOnlineSubsystemONEstoreModule, OnlineSubsystemONEstore);

/** Creates the single ONE store subsystem instance on request of the OnlineSubsystem module. */
class FOnlineFactoryONEstore : public IOnlineFactory
{
public:
	FOnlineFactoryONEstore() = default;

	virtual ~FOnlineFactoryONEstore()
	{
		DestroySubsystem();
	}

	virtual IOnlineSubsystemPtr CreateSubsystem(FName InstanceName) override
	{
		if (!ONEstoreSingleton.IsValid())
		{
			ONEstoreSingleton = MakeShared<FOnlineSubsystemONEstore, ESPMode::ThreadSafe>(InstanceName);
			if (ONEstoreSingleton->IsEnabled())
			{
				if (!ONEstoreSingleton->Init())
				{
					UE_LOG_ONLINE(Warning, TEXT("OnlineSubsystemONEstore failed to initialize"));
					DestroySubsystem();
				}
			}
			else
			{
				UE_LOG_ONLINE(Log, TEXT("OnlineSubsystemONEstore is disabled"));
				DestroySubsystem();
			}
			return ONEstoreSingleton;
		}

		// PIE contexts (ONEstore:Context_N) land here; ONE store only ever has one instance.
		UE_LOG_ONLINE(Warning, TEXT("Can't create more than one instance of the ONE store online subsystem (requested %s)"), *InstanceName.ToString());
		return nullptr;
	}

private:
	void DestroySubsystem()
	{
		if (ONEstoreSingleton.IsValid())
		{
			ONEstoreSingleton->Shutdown();
			ONEstoreSingleton = nullptr;
		}
	}

	static FOnlineSubsystemONEstorePtr ONEstoreSingleton;
};

FOnlineSubsystemONEstorePtr FOnlineFactoryONEstore::ONEstoreSingleton = nullptr;

void FOnlineSubsystemONEstoreModule::StartupModule()
{
	UE_LOG_ONLINE(Display, TEXT("FOnlineSubsystemONEstoreModule::StartupModule()"));

	ONEstoreFactory = new FOnlineFactoryONEstore();

	FOnlineSubsystemModule& OSS = FModuleManager::GetModuleChecked<FOnlineSubsystemModule>("OnlineSubsystem");
	OSS.RegisterPlatformService(ONESTORE_SUBSYSTEM, ONEstoreFactory);
}

void FOnlineSubsystemONEstoreModule::ShutdownModule()
{
	UE_LOG_ONLINE(Display, TEXT("FOnlineSubsystemONEstoreModule::ShutdownModule()"));

	if (FOnlineSubsystemModule* OSS = FModuleManager::GetModulePtr<FOnlineSubsystemModule>("OnlineSubsystem"))
	{
		OSS->UnregisterPlatformService(ONESTORE_SUBSYSTEM);
	}

	delete ONEstoreFactory;
	ONEstoreFactory = nullptr;
}

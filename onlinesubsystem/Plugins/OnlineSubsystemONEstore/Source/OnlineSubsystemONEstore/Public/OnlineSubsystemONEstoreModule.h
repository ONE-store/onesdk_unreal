// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleInterface.h"

class FOnlineFactoryONEstore;

/** Registers the ONE store online subsystem factory with the OnlineSubsystem module. */
class FOnlineSubsystemONEstoreModule : public IModuleInterface
{
public:
	//~ IModuleInterface
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
	virtual bool SupportsDynamicReloading() override { return false; }
	virtual bool SupportsAutomaticShutdown() override { return false; }

private:
	FOnlineFactoryONEstore* ONEstoreFactory = nullptr;
};

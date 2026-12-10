// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleInterface.h"
#include "Logging/LogMacros.h"

ONESTOREONLINECOMMON_API DECLARE_LOG_CATEGORY_EXTERN(LogONEstoreOnline, Log, All);

class FONEstoreOnlineCommonModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
};

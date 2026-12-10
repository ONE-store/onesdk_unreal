// Copyright One store Co., Ltd.

#include "ONEstoreOnlineCommonModule.h"
#include "Misc/ConfigCacheIni.h"
#include "Modules/ModuleManager.h"

DEFINE_LOG_CATEGORY(LogONEstoreOnline);

IMPLEMENT_MODULE(FONEstoreOnlineCommonModule, ONEstoreOnlineCommon);

void FONEstoreOnlineCommonModule::StartupModule()
{
#if PLATFORM_ANDROID
	// Engine/Config/Android/BaseAndroidEngine.ini selects GooglePlay unless the project overrides it.
	// Without the override every stock IAP node silently falls back to the NULL subsystem.
	FString DefaultPlatformService;
	GConfig->GetString(TEXT("OnlineSubsystem"), TEXT("DefaultPlatformService"), DefaultPlatformService, GEngineIni);
	if (!DefaultPlatformService.Equals(TEXT("ONEstore"), ESearchCase::IgnoreCase))
	{
		UE_LOG(LogONEstoreOnline, Warning,
			TEXT("[OnlineSubsystem] DefaultPlatformService is '%s' (expected 'ONEstore'). Add it to Config/Android/AndroidEngine.ini or the stock In-App Purchase nodes will not reach ONE store."),
			*DefaultPlatformService);
	}
#endif
}

void FONEstoreOnlineCommonModule::ShutdownModule()
{
}

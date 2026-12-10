// Copyright One store Co., Ltd.

#include "Modules/ModuleManager.h"
#include "OneSdkBridge.h"
#include "OneSdkSettings.h"

UOneSdkSettings::UOneSdkSettings()
{
}

class FOneSdkModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		UE_LOG(LogOneSdk, Log, TEXT("ONEsdk: ONE store included=%d, Google Play included=%d, App Store included=%d"),
			ONESDK_WITH_ONESTORE, ONESDK_WITH_GOOGLEPLAY, ONESDK_WITH_APPSTORE);

#if PLATFORM_IOS
		// Which ONEsdk iOS binary is bundled - read from the frameworks, so it also shows they are linked and loaded
		const TSharedRef<FJsonObject> NoArgs = MakeShared<FJsonObject>();
		UE_LOG(LogOneSdk, Log, TEXT("ONEsdk iOS: build=%s, flavor=%s"),
			*OneSdkBridge::InvokeSync(TEXT("sdkVersion"), NoArgs), *OneSdkBridge::InvokeSync(TEXT("sdkFlavor"), NoArgs));
#endif
	}
};

IMPLEMENT_MODULE(FOneSdkModule, OneSdk)

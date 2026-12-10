// Copyright One store Co., Ltd.

#include "OneSdkPluginConflict.h"
#include "Interfaces/IPluginManager.h"
#include "Logging/MessageLog.h"

#define LOCTEXT_NAMESPACE "OneSdkPluginConflict"

DEFINE_LOG_CATEGORY_STATIC(LogOneSdkPluginConflict, Log, All);

bool FOneSdkPluginConflict::IsOtherPluginEnabled()
{
	const TSharedPtr<IPlugin> Other = IPluginManager::Get().FindPlugin(TEXT("OnlineSubsystemONEstore"));
	return Other.IsValid() && Other->IsEnabled();
}

FText FOneSdkPluginConflict::Message()
{
	return LOCTEXT("Message", "The OnlineSubsystemONEstore plugin is also enabled in this project. Disable one of the two ONE store plugins (Edit > Plugins): builds are refused while both are enabled, because both write the same Android project settings and handle the same ONE store purchases.");
}

void FOneSdkPluginConflict::ReportAtEditorStart()
{
	if (!IsOtherPluginEnabled())
	{
		return;
	}
	// A warning in the log (the build itself is stopped by the module rules); the Message Log entry below is the error
	UE_LOG(LogOneSdkPluginConflict, Warning, TEXT("%s"), *Message().ToString());
	if (!IsRunningCommandlet())
	{
		FMessageLog Log(TEXT("OneSdk"));
		Log.Error(Message());
		Log.Notify(LOCTEXT("Notify", "ONEsdk: OnlineSubsystemONEstore is also enabled in this project"), EMessageSeverity::Error, true);
	}
}

#undef LOCTEXT_NAMESPACE

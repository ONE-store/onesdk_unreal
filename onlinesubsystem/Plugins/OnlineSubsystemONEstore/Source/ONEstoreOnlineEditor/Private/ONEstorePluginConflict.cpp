// Copyright One store Co., Ltd.

#include "ONEstorePluginConflict.h"
#include "ONEstoreStoreChecker.h"
#include "Interfaces/IPluginManager.h"
#include "Logging/MessageLog.h"

#define LOCTEXT_NAMESPACE "ONEstorePluginConflict"

DEFINE_LOG_CATEGORY_STATIC(LogONEstorePluginConflict, Log, All);

bool FONEstorePluginConflict::IsOtherPluginEnabled()
{
	const TSharedPtr<IPlugin> Other = IPluginManager::Get().FindPlugin(TEXT("OneSdk"));
	return Other.IsValid() && Other->IsEnabled();
}

FText FONEstorePluginConflict::Message()
{
	return LOCTEXT("Message", "The ONEsdk plugin (OneSdk) is also enabled in this project. Disable one of the two ONE store plugins (Edit > Plugins): builds are refused while both are enabled, because both write the same Android project settings and handle the same ONE store purchases.");
}

void FONEstorePluginConflict::ReportAtEditorStart()
{
	if (!IsOtherPluginEnabled())
	{
		return;
	}
	// A warning in the log (the build itself is stopped by the module rules); the Message Log entry below is the error
	UE_LOG(LogONEstorePluginConflict, Warning, TEXT("%s"), *Message().ToString());
	if (!IsRunningCommandlet())
	{
		FMessageLog Log(FONEstoreStoreChecker::MessageLogName());
		Log.Error(Message());
		Log.Notify(LOCTEXT("Notify", "ONE store: the ONEsdk plugin is also enabled in this project"), EMessageSeverity::Error, true);
	}
}

#undef LOCTEXT_NAMESPACE

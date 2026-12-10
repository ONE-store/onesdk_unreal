// Copyright One store Co., Ltd.

#include "ONEstoreAndroidStoreSwitcher.h"
#include "ONEstorePluginConflict.h"
#include "ONEstoreRuntimeSettings.h"
#include "ONEstoreRuntimeSettingsCustomization.h"
#include "ONEstoreStoreApplier.h"
#include "ONEstoreStoreChecker.h"
#include "Editor.h"
#include "HAL/IConsoleManager.h"
#include "MessageLogModule.h"
#include "Modules/ModuleManager.h"
#include "PropertyEditorModule.h"

#define LOCTEXT_NAMESPACE "ONEstoreOnlineEditor"

/**
 * Registers Store Profiles on the ONE store settings page, the Message Log listing for Release Check, and the console command
 *   ONEstore.SwitchAndroidStore <ONEstore|GooglePlay>
 * which does the same as Apply Store headlessly (UnrealEditor-Cmd -ExecCmds=...). The ONEstoreApplyStore commandlet is the CI entry point.
 */
class FONEstoreOnlineEditorModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		FPropertyEditorModule& PropertyEditor = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor");
		PropertyEditor.RegisterCustomClassLayout(UONEstoreRuntimeSettings::StaticClass()->GetFName(),
			FOnGetDetailCustomizationInstance::CreateStatic(&FONEstoreRuntimeSettingsCustomization::MakeInstance));

		// Where Release Check results go: Window > Message Log > ONE store
		FMessageLogModule& MessageLog = FModuleManager::LoadModuleChecked<FMessageLogModule>("MessageLog");
		MessageLog.RegisterLogListing(FONEstoreStoreChecker::MessageLogName(), LOCTEXT("MessageLogLabel", "ONE store"));

		SwitchCommand = MakeUnique<FAutoConsoleCommand>(
			TEXT("ONEstore.SwitchAndroidStore"),
			TEXT("Same as Apply Store: ONEstore.SwitchAndroidStore <ONEstore|GooglePlay>. Wires Android builds to the store (Config/Android/AndroidEngine.ini) and applies its store profile."),
			FConsoleCommandWithArgsDelegate::CreateStatic(&FONEstoreOnlineEditorModule::HandleSwitchCommand));

		// Both ONE store plugins in one project: say so once the editor is up (a commandlet only gets the log line)
		if (IsRunningCommandlet())
		{
			FONEstorePluginConflict::ReportAtEditorStart();
		}
		else
		{
			EditorInitializedHandle = FEditorDelegates::OnEditorInitialized.AddLambda([](double) { FONEstorePluginConflict::ReportAtEditorStart(); });
		}
	}

	virtual void ShutdownModule() override
	{
		FEditorDelegates::OnEditorInitialized.Remove(EditorInitializedHandle);
		SwitchCommand.Reset();
		if (FPropertyEditorModule* PropertyEditor = FModuleManager::GetModulePtr<FPropertyEditorModule>("PropertyEditor"))
		{
			PropertyEditor->UnregisterCustomClassLayout(UONEstoreRuntimeSettings::StaticClass()->GetFName());
		}
		if (FMessageLogModule* MessageLog = FModuleManager::GetModulePtr<FMessageLogModule>("MessageLog"))
		{
			MessageLog->UnregisterLogListing(FONEstoreStoreChecker::MessageLogName());
		}
	}

private:
	static void HandleSwitchCommand(const TArray<FString>& Args)
	{
		EONEstoreAndroidStore Store = EONEstoreAndroidStore::Unknown;
		if (Args.Num() == 1)
		{
			if (Args[0].Equals(TEXT("ONEstore"), ESearchCase::IgnoreCase))        { Store = EONEstoreAndroidStore::ONEstore; }
			else if (Args[0].Equals(TEXT("GooglePlay"), ESearchCase::IgnoreCase)) { Store = EONEstoreAndroidStore::GooglePlay; }
		}
		if (Store == EONEstoreAndroidStore::Unknown)
		{
			FString Detail;
			const EONEstoreAndroidStore Current = FONEstoreAndroidStoreSwitcher::DetectCurrentStore(&Detail);
			UE_LOG(LogTemp, Display, TEXT("ONEstore.SwitchAndroidStore <ONEstore|GooglePlay> - current: %s (%s)"), FONEstoreAndroidStoreSwitcher::StoreName(Current), *Detail);
			return;
		}
		TArray<FString> Log;
		const bool bOk = FONEstoreStoreApplier::Apply(Store, Log);
		for (const FString& Line : Log)
		{
			UE_LOG(LogTemp, Display, TEXT("ONEstore.SwitchAndroidStore: %s"), *Line);
		}
		if (!bOk)
		{
			UE_LOG(LogTemp, Error, TEXT("ONEstore.SwitchAndroidStore %s failed"), FONEstoreAndroidStoreSwitcher::StoreName(Store));
		}
	}

	TUniquePtr<FAutoConsoleCommand> SwitchCommand;
	FDelegateHandle EditorInitializedHandle;
};

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FONEstoreOnlineEditorModule, ONEstoreOnlineEditor)

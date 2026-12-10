// Copyright One store Co., Ltd.

#include "Editor.h"
#include "MessageLogModule.h"
#include "Modules/ModuleManager.h"
#include "OneSdkPluginConflict.h"
#include "OneSdkSettings.h"
#include "OneSdkSettingsCustomization.h"
#include "PropertyEditorModule.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/UnrealType.h"

#define LOCTEXT_NAMESPACE "OneSdkEditor"

class FOneSdkEditorModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		FPropertyEditorModule& PropertyEditor = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor");
		PropertyEditor.RegisterCustomClassLayout(UOneSdkSettings::StaticClass()->GetFName(),
			FOnGetDetailCustomizationInstance::CreateStatic(&FOneSdkSettingsCustomization::MakeInstance));

		// Where Release Check results go: Window > Message Log > ONEsdk
		FMessageLogModule& MessageLog = FModuleManager::LoadModuleChecked<FMessageLogModule>("MessageLog");
		MessageLog.RegisterLogListing(TEXT("OneSdk"), LOCTEXT("MessageLogLabel", "ONEsdk"));

		// The iOS store profile has no Apply button (iOS has one store), so an edit goes to the iOS project settings right away
		SettingChangedHandle = GetMutableDefault<UOneSdkSettings>()->OnSettingChanged().AddLambda([](UObject*, FPropertyChangedEvent& Event)
		{
			if (Event.ChangeType != EPropertyChangeType::Interactive && Event.GetMemberPropertyName() == GET_MEMBER_NAME_CHECKED(UOneSdkSettings, AppStoreProfile))
			{
				FOneSdkSettingsCustomization::OnIosProfileEdited();
			}
		});

		// Both ONE store plugins in one project: say so once the editor is up (a commandlet only gets the log line)
		if (IsRunningCommandlet())
		{
			FOneSdkPluginConflict::ReportAtEditorStart();
		}
		else
		{
			EditorInitializedHandle = FEditorDelegates::OnEditorInitialized.AddLambda([](double) { FOneSdkPluginConflict::ReportAtEditorStart(); });
		}
	}

	virtual void ShutdownModule() override
	{
		FEditorDelegates::OnEditorInitialized.Remove(EditorInitializedHandle);
		if (FPropertyEditorModule* PropertyEditor = FModuleManager::GetModulePtr<FPropertyEditorModule>("PropertyEditor"))
		{
			PropertyEditor->UnregisterCustomClassLayout(UOneSdkSettings::StaticClass()->GetFName());
		}
		if (FMessageLogModule* MessageLog = FModuleManager::GetModulePtr<FMessageLogModule>("MessageLog"))
		{
			MessageLog->UnregisterLogListing(TEXT("OneSdk"));
		}
		if (UObjectInitialized())
		{
			GetMutableDefault<UOneSdkSettings>()->OnSettingChanged().Remove(SettingChangedHandle);
		}
	}

private:
	FDelegateHandle SettingChangedHandle;
	FDelegateHandle EditorInitializedHandle;
};

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FOneSdkEditorModule, OneSdkEditor)

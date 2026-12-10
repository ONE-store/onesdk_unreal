// Copyright One store Co., Ltd.

#include "ONEstoreStorePackager.h"
#include "ONEstorePluginConflict.h"
#include "ONEstoreStoreApplier.h"
#include "ONEstoreStoreChecker.h"
#include "Async/Async.h"
#include "Containers/Ticker.h"
#include "FileHelpers.h"
#include "Framework/Docking/TabManager.h"
#include "Framework/Notifications/NotificationManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/MonitoredProcess.h"
#include "Misc/Paths.h"
#include "Widgets/Notifications/SNotificationList.h"

DEFINE_LOG_CATEGORY_STATIC(LogONEstorePackage, Log, All);

#define LOCTEXT_NAMESPACE "ONEstoreStorePackager"

namespace
{
	bool bPackaging = false;
	TSharedPtr<FMonitoredProcess> Process;
	TWeakPtr<SNotificationItem> PendingItem;

	constexpr float StartDelaySeconds = 2.5f;

	FText PackageStoreLabel(EONEstoreAndroidStore Store)
	{
		return Store == EONEstoreAndroidStore::GooglePlay ? LOCTEXT("GooglePlay", "Google Play") : LOCTEXT("ONEstore", "ONE store");
	}

	void Notify(const FText& Title, const TArray<FString>& Lines, bool bOk)
	{
		FNotificationInfo Info(Title);
		Info.SubText = FText::FromString(FString::Join(Lines, TEXT("\n")));
		Info.ExpireDuration = bOk ? 6.f : 10.f;
		Info.bUseSuccessFailIcons = true;
		if (TSharedPtr<SNotificationItem> Item = FSlateNotificationManager::Get().AddNotification(Info))
		{
			Item->SetCompletionState(bOk ? SNotificationItem::CS_Success : SNotificationItem::CS_Fail);
		}
	}

	void ShowOutputLog()
	{
		FGlobalTabmanager::Get()->TryInvokeTab(FName(TEXT("OutputLog")));
	}

	FString AndroidArg(const TCHAR* Key, const TCHAR* Value)
	{
		return FString::Printf(TEXT("-ini:Engine:[/Script/AndroidRuntimeSettings.AndroidRuntimeSettings]:%s=%s"), Key, Value);
	}

	FString QuoteArg(const FString& Arg)
	{
		return Arg.Contains(TEXT(" ")) ? FString::Printf(TEXT("\"%s\""), *Arg) : Arg;
	}

	void Finish(bool bOk, bool bCanceled, const FString& Archive)
	{
		if (!bPackaging)
		{
			return;
		}
		FONEstoreStoreApplier::RestoreLocalFiles();
		// The script swapped Config/Android/AndroidEngine.ini for the run and put it back
		FONEstoreAndroidStoreSwitcher::InvalidateCache();
		bPackaging = false;
		Process.Reset();

		if (TSharedPtr<SNotificationItem> Item = PendingItem.Pin())
		{
			Item->SetText(bCanceled ? LOCTEXT("Canceled", "ONE store: Packaging canceled")
				: bOk ? LOCTEXT("Done", "ONE store: Packaging finished") : LOCTEXT("Failed", "ONE store: Packaging failed"));
			Item->SetSubText(bOk ? FText::GetEmpty() : LOCTEXT("FailedSub", "See LogONEstorePackage in the Output Log"));
			Item->SetCompletionState(bOk ? SNotificationItem::CS_Success : SNotificationItem::CS_Fail);
			Item->ExpireAndFadeout();
		}
		PendingItem.Reset();

		if (bOk)
		{
			// UAT writes the package to <archive>/Android_<cook flavor>
			const FString Output = Archive / TEXT("Android_ASTC");
			FPlatformProcess::ExploreFolder(*(FPaths::DirectoryExists(Output) ? Output : Archive));
		}
		else if (!bCanceled)
		{
			ShowOutputLog();
		}
	}

	// The packaging itself. Package shows a notification and calls this after StartDelaySeconds, with bPackaging already true
	void StartPackage(EONEstoreAndroidStore Store, bool bShipping)
	{
		// Unsaved assets are not cooked, so ask first like the editor's Package Project
		if (!FEditorFileUtils::SaveDirtyPackages(true, true, true))
		{
			bPackaging = false;
			return;
		}

		const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("OnlineSubsystemONEstore"));
		const FString Script = Plugin.IsValid() ? FPaths::ConvertRelativePathToFull(Plugin->GetBaseDir() / TEXT("Scripts/PackageForStore.ps1")) : FString();
		if (Script.IsEmpty() || !FPaths::FileExists(Script))
		{
			bPackaging = false;
			Notify(LOCTEXT("NoScript", "ONE store: Scripts/PackageForStore.ps1 not found"), { Script }, false);
			return;
		}

		TArray<FString> Log;
		TArray<FString> StoreArgs;
		FONEstoreStoreApplier::BackupLocalFiles();
		if (!FONEstoreStoreApplier::BuildOverrideArgs(Store, StoreArgs, Log))
		{
			FONEstoreStoreApplier::RestoreLocalFiles();
			bPackaging = false;
			Notify(LOCTEXT("ArgsFailed", "ONE store: Failed to apply the store profile"), Log, false);
			return;
		}

		const FString StoreName = FONEstoreAndroidStoreSwitcher::StoreName(Store);
		const FString Config = bShipping ? TEXT("Shipping") : TEXT("Development");
		const FString Project = FPaths::ConvertRelativePathToFull(FPaths::GetProjectFilePath());
		const FString Archive = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("Build/Packages") / (StoreName + TEXT("-") + Config));
		const FString EditorCmd = FPaths::ConvertRelativePathToFull(FPaths::EngineDir() / TEXT("Binaries/Win64/UnrealEditor-Cmd.exe"));

		// -NoEditorBuild / -nocompileeditor / -skipbuildeditor: this editor is already built and running (Live Coding blocks an editor build).
		// The script swaps the store sections of the ini files for the run and restores them, so the applied store is not changed
		TArray<FString> Args = {
			TEXT("-NoProfile"), TEXT("-NonInteractive"), TEXT("-ExecutionPolicy"), TEXT("Bypass"),
			TEXT("-File"), QuoteArg(Script),
			TEXT("-Store"), StoreName,
			TEXT("-Project"), QuoteArg(Project),
			TEXT("-ClientConfig"), Config,
			TEXT("-NoEditorBuild"),
			TEXT("-archive"), QuoteArg(TEXT("-archivedirectory=") + Archive),
			TEXT("-nocompileeditor"), TEXT("-skipbuildeditor"),
			QuoteArg(TEXT("-unrealexe=") + EditorCmd),
		};
		Args.Append(StoreArgs);
		if (bShipping)
		{
			// Store upload AAB: release key signing, and game data inside the bundle because stores do not take OBB files
			Args.Add(TEXT("-distribution"));
			Args.Add(AndroidArg(TEXT("bPackageDataInsideApk"), TEXT("True")));
			Args.Add(AndroidArg(TEXT("bEnableBundle"), TEXT("True")));
		}

		FString SystemRoot = FPlatformMisc::GetEnvironmentVariable(TEXT("SystemRoot"));
		if (SystemRoot.IsEmpty())
		{
			SystemRoot = TEXT("C:\\Windows");
		}
		const FString PowerShell = SystemRoot / TEXT("System32/WindowsPowerShell/v1.0/powershell.exe");
		const FString Params = FString::Join(Args, TEXT(" "));
		UE_LOG(LogONEstorePackage, Display, TEXT("%s %s"), *PowerShell, *Params);
		for (const FString& Line : Log)
		{
			UE_LOG(LogONEstorePackage, Display, TEXT("Profile: %s"), *Line);
		}

		Process = MakeShared<FMonitoredProcess>(PowerShell, Params, /*bHidden*/ true, /*bCreatePipes*/ true);
		Process->OnOutput().BindLambda([](FString Output)
		{
			UE_LOG(LogONEstorePackage, Display, TEXT("%s"), *Output);
		});
		Process->OnCanceled().BindLambda([Archive]()
		{
			AsyncTask(ENamedThreads::GameThread, [Archive]() { Finish(false, true, Archive); });
		});
		Process->OnCompleted().BindLambda([Archive](int32 ReturnCode)
		{
			UE_LOG(LogONEstorePackage, Display, TEXT("PackageForStore.ps1 exited with %d"), ReturnCode);
			AsyncTask(ENamedThreads::GameThread, [Archive, ReturnCode]() { Finish(ReturnCode == 0, false, Archive); });
		});

		FNotificationInfo Info(FText::Format(bShipping ? LOCTEXT("BuildingAab", "ONE store: Building {0} Release AAB") : LOCTEXT("BuildingApk", "ONE store: Building {0} Test APK"), PackageStoreLabel(Store)));
		Info.SubText = LOCTEXT("BuildingSub", "PackageForStore.ps1 is running. Do not change project settings until it finishes.");
		Info.bFireAndForget = false;
		Info.ExpireDuration = 3.f;
		Info.Hyperlink = FSimpleDelegate::CreateStatic(&ShowOutputLog);
		Info.HyperlinkText = LOCTEXT("ShowLog", "Show Output Log");
		Info.ButtonDetails.Add(FNotificationButtonInfo(LOCTEXT("Cancel", "Cancel"), LOCTEXT("CancelTip", "Stops the build. The next PackageForStore run restores any ini file left changed"),
			FSimpleDelegate::CreateLambda([]() { if (Process.IsValid()) { Process->Cancel(/*bKillTree*/ true); } }), SNotificationItem::CS_Pending));
		PendingItem = FSlateNotificationManager::Get().AddNotification(Info);
		if (TSharedPtr<SNotificationItem> Item = PendingItem.Pin())
		{
			Item->SetCompletionState(SNotificationItem::CS_Pending);
		}

		if (!Process->Launch())
		{
			UE_LOG(LogONEstorePackage, Error, TEXT("Could not start %s"), *PowerShell);
			Finish(false, false, Archive);
		}
	}
}

bool FONEstoreStorePackager::IsPackaging()
{
	return bPackaging;
}

void FONEstoreStorePackager::Package(EONEstoreAndroidStore Store, bool bShipping)
{
	if (Store == EONEstoreAndroidStore::Unknown)
	{
		Notify(LOCTEXT("UnknownStore", "ONE store: Apply ONE store or Google Play first"), {}, false);
		return;
	}
	if (bPackaging)
	{
		Notify(LOCTEXT("Busy", "ONE store: Packaging is already in progress"), {}, false);
		return;
	}

	// Both ONE store plugins in one project: the module rules would refuse the build, so say why before starting
	if (FONEstorePluginConflict::IsOtherPluginEnabled())
	{
		Notify(LOCTEXT("PluginConflict", "ONE store: Packaging did not start"), { FONEstorePluginConflict::Message().ToString() }, false);
		return;
	}

	// Release builds check first and report errors right away without waiting
	if (bShipping)
	{
		const TArray<FONEstoreCheckItem> Items = FONEstoreStoreChecker::Check(Store);
		if (FONEstoreStoreChecker::HasErrors(Items))
		{
			FONEstoreStoreChecker::ReportToMessageLog(Store, Items);
			Notify(LOCTEXT("CheckFailed", "ONE store: Release Check found errors, so packaging did not start"), { TEXT("See Message Log > ONE store") }, false);
			return;
		}
	}

	// Mark packaging as busy now so another click does not start a second build, then start after a short delay
	bPackaging = true;
	FNotificationInfo Info(FText::Format(bShipping ? LOCTEXT("StartingAab", "Starting {0} Release AAB build") : LOCTEXT("StartingApk", "Starting {0} Test APK build"), PackageStoreLabel(Store)));
	Info.SubText = LOCTEXT("StartingSub", "The build starts in a moment. The output folder opens when it finishes.");
	Info.ExpireDuration = StartDelaySeconds + 1.f;
	FSlateNotificationManager::Get().AddNotification(Info);

	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Store, bShipping](float)
	{
		StartPackage(Store, bShipping);
		return false;
	}), StartDelaySeconds);
}

#undef LOCTEXT_NAMESPACE

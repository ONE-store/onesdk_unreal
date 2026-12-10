// Copyright One store Co., Ltd.

#include "OneSdkStorePackager.h"
#include "Async/Async.h"
#include "Containers/Ticker.h"
#include "FileHelpers.h"
#include "Framework/Notifications/NotificationManager.h"
#include "HAL/FileManager.h"
#include "IUATHelperModule.h"
#include "HAL/PlatformProcess.h"
#include "Misc/Paths.h"
#include "OneSdkIosApplier.h"
#include "OneSdkStoreApplier.h"
#include "OneSdkPluginConflict.h"
#include "OneSdkStoreChecker.h"
#include "Styling/AppStyle.h"
#include "UnrealEdMisc.h"
#include "Widgets/Notifications/SNotificationList.h"

#define LOCTEXT_NAMESPACE "OneSdkStorePackager"

namespace
{
	bool bPackaging = false;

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

	FString AndroidArg(const TCHAR* Key, const TCHAR* Value)
	{
		return FString::Printf(TEXT("-ini:Engine:[/Script/AndroidRuntimeSettings.AndroidRuntimeSettings]:%s=%s"), Key, Value);
	}

	constexpr float StartDelaySeconds = 2.5f;

	// UnrealEditor-Cmd of this engine. UAT cooks with it instead of building the editor again (the editor is running)
	FString EditorCmdPath()
	{
#if PLATFORM_WINDOWS
		return FPaths::ConvertRelativePathToFull(FPaths::EngineDir() / TEXT("Binaries/Win64/UnrealEditor-Cmd.exe"));
#else
		return FUnrealEdMisc::Get().GetExecutableForCommandlets();
#endif
	}

	// The newest .xcarchive in Xcode's archive library (~/Library/Developer/Xcode/Archives/<date>/). Empty when there is none
	FString FindLatestXcodeArchive()
	{
		const FString Library = FString(FPlatformProcess::UserHomeDir()) / TEXT("Library/Developer/Xcode/Archives");
		TArray<FString> Archives;
		IFileManager::Get().FindFilesRecursive(Archives, *Library, TEXT("*.xcarchive"), false, true);

		FString Latest;
		FDateTime LatestTime = FDateTime::MinValue();
		for (const FString& Archive : Archives)
		{
			const FDateTime Time = IFileManager::Get().GetTimeStamp(*Archive);
			if (Time > LatestTime)
			{
				LatestTime = Time;
				Latest = Archive;
			}
		}
		return Latest;
	}

	// The packaging itself. Package shows a notification and calls this after StartDelaySeconds, with bPackaging already true
	void StartPackage(EOneSdkFlavor Flavor, bool bShipping)
	{
		// Unsaved assets are not cooked, so ask first like the editor's Package Project
		if (!FEditorFileUtils::SaveDirtyPackages(true, true, true))
		{
			bPackaging = false;
			return;
		}

		TArray<FString> Log;
		FOneSdkStoreApplier::CleanAndroidBuildCache(Log);
		FOneSdkStoreApplier::BackupLocalFiles();
		FString StoreArgs;
		if (!FOneSdkStoreApplier::BuildOverrideArgs(Flavor, StoreArgs, Log))
		{
			FOneSdkStoreApplier::RestoreLocalFiles();
			bPackaging = false;
			Notify(LOCTEXT("ArgsFailed", "ONEsdk: Failed to apply the store profile"), Log, false);
			return;
		}

		const FString FlavorName = StaticEnum<EOneSdkFlavor>()->GetNameStringByValue(static_cast<int64>(Flavor));
		const FString Config = bShipping ? TEXT("Shipping") : TEXT("Development");
		const FString Project = FPaths::ConvertRelativePathToFull(FPaths::GetProjectFilePath());
		const FString Archive = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("Build/Packages") / (FlavorName + TEXT("-") + Config));
		const FString EditorCmd = EditorCmdPath();

		// Flavor goes through -ini: Build.cs reads the ini hierarchy, and the editor process environment stays untouched
		FString CommandLine = FString::Printf(
			TEXT("-ScriptsForProject=\"%s\" BuildCookRun -project=\"%s\" -noP4 -platform=Android -cookflavor=ASTC -clientconfig=%s")
			TEXT(" -build -cook -stage -pak -package -archive -archivedirectory=\"%s\" -nocompileeditor -skipbuildeditor -unrealexe=\"%s\" -utf8output")
			TEXT(" \"-ini:Engine:[/Script/OneSdk.OneSdkSettings]:Flavor=%s\" %s"),
			*Project, *Project, *Config, *Archive, *EditorCmd, *FlavorName, *StoreArgs);
		if (bShipping)
		{
			// Store upload AAB: release key signing, and game data inside the bundle because stores do not take OBB files
			CommandLine += TEXT(" -distribution ") + AndroidArg(TEXT("bPackageDataInsideApk"), TEXT("True"))
				+ TEXT(" ") + AndroidArg(TEXT("bEnableBundle"), TEXT("True"));
		}

		const FText TaskName = FText::Format(LOCTEXT("TaskName", "ONEsdk {0} {1}"), FText::FromString(FlavorName), FText::FromString(Config));
		IUATHelperModule::Get().CreateUatTask(CommandLine, FText::FromString(TEXT("Android")), TaskName, TaskName,
			FAppStyle::Get().GetBrush(TEXT("MainFrame.PackageProject")), nullptr,
			[Archive](FString Result, double)
			{
				// Called on the UAT process thread. Restore files and open the folder on the game thread
				AsyncTask(ENamedThreads::GameThread, [Archive, Result]()
				{
					FOneSdkStoreApplier::RestoreLocalFiles();
					bPackaging = false;
					if (Result == TEXT("Completed"))
					{
						// The output is in Archive/Android_ASTC
						const FString Output = Archive / TEXT("Android_ASTC");
						FPlatformProcess::ExploreFolder(*(FPaths::DirectoryExists(Output) ? Output : Archive));
					}
				});
			},
			Archive);
	}

	void StartPackageIos(bool bShipping)
	{
		if (!FEditorFileUtils::SaveDirtyPackages(true, true, true))
		{
			bPackaging = false;
			return;
		}

		// iOS has one profile, so it is written to the project and the build uses the project settings as they are
		TArray<FString> Log;
		if (!FOneSdkIosApplier::Apply(Log))
		{
			bPackaging = false;
			Notify(LOCTEXT("IosApplyFailed", "ONEsdk: Failed to apply the iOS store profile"), Log, false);
			return;
		}

		const FString Config = bShipping ? TEXT("Shipping") : TEXT("Development");
		const FString Project = FPaths::ConvertRelativePathToFull(FPaths::GetProjectFilePath());
		const FString Archive = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("Build/Packages") / (TEXT("AppStore-") + Config));

		FString CommandLine = FString::Printf(
			TEXT("-ScriptsForProject=\"%s\" BuildCookRun -project=\"%s\" -noP4 -platform=IOS -clientconfig=%s")
			TEXT(" -build -cook -stage -pak -package -nocompileeditor -skipbuildeditor -unrealexe=\"%s\" -utf8output"),
			*Project, *Project, *Config, *EditorCmdPath());
		if (bShipping)
		{
			// App Store build: Xcode archives it into its own library, where Organizer lists it for validation and upload
			CommandLine += TEXT(" -distribution");
		}
		else
		{
			CommandLine += FString::Printf(TEXT(" -archive -archivedirectory=\"%s\""), *Archive);
		}

		const FText TaskName = FText::Format(LOCTEXT("IosTaskName", "ONEsdk iOS {0}"), FText::FromString(Config));
		IUATHelperModule::Get().CreateUatTask(CommandLine, FText::FromString(TEXT("IOS")), TaskName, TaskName,
			FAppStyle::Get().GetBrush(TEXT("MainFrame.PackageProject")), nullptr,
			[Archive, bShipping](FString Result, double)
			{
				// Called on the UAT process thread. Open the folder on the game thread
				AsyncTask(ENamedThreads::GameThread, [Archive, bShipping, Result]()
				{
					bPackaging = false;
					if (Result != TEXT("Completed"))
					{
						return;
					}
					if (bShipping)
					{
						const FString XcodeArchive = FindLatestXcodeArchive();
						if (!XcodeArchive.IsEmpty())
						{
							FPlatformProcess::ExploreFolder(*FPaths::GetPath(XcodeArchive));
						}
					}
					else
					{
						// The app is in Archive/IOS
						const FString Output = Archive / TEXT("IOS");
						FPlatformProcess::ExploreFolder(*(FPaths::DirectoryExists(Output) ? Output : Archive));
					}
				});
			},
			bShipping ? FString() : Archive);
	}
}

bool FOneSdkStorePackager::IsPackaging()
{
	return bPackaging;
}

void FOneSdkStorePackager::Package(EOneSdkFlavor Flavor, bool bShipping)
{
	if (bPackaging)
	{
		Notify(LOCTEXT("Busy", "ONEsdk: Packaging is already in progress"), {}, false);
		return;
	}

	// Both ONE store plugins in one project: the module rules would refuse the build, so say why before starting
	if (FOneSdkPluginConflict::IsOtherPluginEnabled())
	{
		Notify(LOCTEXT("PluginConflict", "ONEsdk: Packaging did not start"), { FOneSdkPluginConflict::Message().ToString() }, false);
		return;
	}

	// Release builds check first and report errors right away without waiting
	if (bShipping)
	{
		const TArray<FOneSdkCheckItem> Items = FOneSdkStoreChecker::Check(Flavor);
		if (FOneSdkStoreChecker::HasErrors(Items))
		{
			FOneSdkStoreChecker::ReportToMessageLog(Flavor, Items);
			Notify(LOCTEXT("CheckFailed", "ONEsdk: Release Check found errors, so packaging did not start"), { TEXT("See Message Log > ONEsdk") }, false);
			return;
		}
	}

	// Show what is being built, then start after a short delay. Mark packaging as busy now so another click does not start a second build
	bPackaging = true;
	const FText Store = Flavor == EOneSdkFlavor::OneStore ? LOCTEXT("OneStore", "ONE store")
		: Flavor == EOneSdkFlavor::GooglePlay ? LOCTEXT("GooglePlay", "Google Play") : LOCTEXT("Both", "Both");
	FNotificationInfo Info(bShipping
		? FText::Format(LOCTEXT("StartingAab", "Starting {0} Release AAB build"), Store)
		: FText::Format(LOCTEXT("StartingApk", "Starting {0} Test APK build"), Store));
	Info.SubText = LOCTEXT("StartingSub", "The build starts in a moment. The output folder opens when it finishes.");
	Info.ExpireDuration = StartDelaySeconds + 1.f;
	FSlateNotificationManager::Get().AddNotification(Info);

	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Flavor, bShipping](float)
	{
		StartPackage(Flavor, bShipping);
		return false;
	}), StartDelaySeconds);
}

bool FOneSdkStorePackager::CanPackageIos()
{
	return PLATFORM_MAC != 0;
}

void FOneSdkStorePackager::PackageIos(bool bShipping)
{
	if (!CanPackageIos())
	{
		Notify(LOCTEXT("IosNeedsMac", "ONEsdk: iOS packaging needs a Mac"), {}, false);
		return;
	}
	if (bPackaging)
	{
		Notify(LOCTEXT("Busy", "ONEsdk: Packaging is already in progress"), {}, false);
		return;
	}

	// Both ONE store plugins in one project: the module rules would refuse the build, so say why before starting
	if (FOneSdkPluginConflict::IsOtherPluginEnabled())
	{
		Notify(LOCTEXT("PluginConflict", "ONEsdk: Packaging did not start"), { FOneSdkPluginConflict::Message().ToString() }, false);
		return;
	}

	// Release builds check first and report errors right away without waiting
	if (bShipping)
	{
		const TArray<FOneSdkCheckItem> Items = FOneSdkStoreChecker::CheckIos();
		if (FOneSdkStoreChecker::HasErrors(Items))
		{
			FOneSdkStoreChecker::ReportIosToMessageLog(Items);
			Notify(LOCTEXT("CheckFailed", "ONEsdk: Release Check found errors, so packaging did not start"), { TEXT("See Message Log > ONEsdk") }, false);
			return;
		}
	}

	bPackaging = true;
	FNotificationInfo Info(bShipping ? LOCTEXT("StartingArchive", "Starting iOS release archive build") : LOCTEXT("StartingIosApp", "Starting iOS test app build"));
	Info.SubText = bShipping
		? LOCTEXT("StartingArchiveSub", "The build starts in a moment. The archive folder opens when it finishes.")
		: LOCTEXT("StartingSub", "The build starts in a moment. The output folder opens when it finishes.");
	Info.ExpireDuration = StartDelaySeconds + 1.f;
	FSlateNotificationManager::Get().AddNotification(Info);

	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([bShipping](float)
	{
		StartPackageIos(bShipping);
		return false;
	}), StartDelaySeconds);
}

#undef LOCTEXT_NAMESPACE

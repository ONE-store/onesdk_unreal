// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"

/**
 * ONEsdk and OnlineSubsystemONEstore are two separate ONE store plugins, and a project uses one of them: both write the same
 * Android project settings and both handle the same ONE store purchases. The module rules (OneSdk.Build.cs) refuse a build with
 * both enabled. An editor that still loads both (plugins installed as binaries) says why: settings screen, Message Log,
 * Release Check and the build buttons
 */
struct FOneSdkPluginConflict
{
	/** Whether the OnlineSubsystemONEstore plugin is enabled in this project as well */
	static bool IsOtherPluginEnabled();

	/** What is wrong and what to do */
	static FText Message();

	/** Editor start: writes the message to the ONEsdk Message Log and shows a notification. Does nothing without the other plugin */
	static void ReportAtEditorStart();
};

// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "OneSdkApplyStoreCommandlet.generated.h"

/**
 * Applies a store from the command line - same as Apply Store and Release Check in Project Settings.
 *
 *   UnrealEditor-Cmd.exe <project> -run=OneSdkApplyStore -Store=OneStore|GooglePlay|All
 *       Saves Flavor and its profile (package name, app name, signing key, version, ...) to DefaultEngine.ini and writes the icons
 *   UnrealEditor-Cmd.exe <project> -run=OneSdkApplyStore -Store=GooglePlay -ArgsFile=<path>
 *       Leaves DefaultEngine.ini as is, writes only the icons and Config/UserEngine.ini (backed up to Intermediate/OneSdkStoreBackup first),
 *       and writes the matching RunUAT arguments (-ini:...) to <path> on one line (for build scripts, which restore the backup after the build)
 *   UnrealEditor-Cmd <project> -run=OneSdkApplyStore -Store=AppStore
 *       iOS: saves the iOS store profile (bundle ID, app name, version, signing) to DefaultEngine.ini and writes the app icons.
 *       -ArgsFile does not apply: iOS has one store, so the profile stays in the project
 *   With -Check, runs the release check first and returns 1 without changing anything if it finds errors
 */
UCLASS()
class UOneSdkApplyStoreCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	UOneSdkApplyStoreCommandlet();

	virtual int32 Main(const FString& Params) override;
};

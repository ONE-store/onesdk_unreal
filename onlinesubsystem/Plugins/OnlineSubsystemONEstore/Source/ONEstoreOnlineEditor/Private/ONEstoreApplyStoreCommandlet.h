// Copyright One store Co., Ltd.

#pragma once

#include "Commandlets/Commandlet.h"
#include "ONEstoreApplyStoreCommandlet.generated.h"

/**
 * Applies a store profile or runs the release check from the command line (CI).
 *
 *   UnrealEditor-Cmd <Project> -run=ONEstoreApplyStore -Store=ONEstore|GooglePlay [-Check] [-ArgsFile=<path>]
 *
 *  - No -ArgsFile: same as Apply Store in Project Settings (writes DefaultEngine.ini, AndroidEngine.ini, UserEngine.ini, icons)
 *  - -ArgsFile: leaves DefaultEngine.ini alone, writes the profile's -ini overrides for one build to that file (one line), and backs up
 *    the local files it changes (UserEngine.ini, icons) to Intermediate/ONEstoreStoreBackup. PackageForStore.ps1 -StoreProfile uses this
 *    and restores the backup after the build
 *  - -Check: runs the release check first and fails on errors
 */
UCLASS()
class UONEstoreApplyStoreCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	UONEstoreApplyStoreCommandlet();

	virtual int32 Main(const FString& Params) override;
};

// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "ONEstoreAndroidStoreSwitcher.h"

/**
 * Builds one store's Android package from the editor with Scripts/PackageForStore.ps1 (the same script CI uses), so a Google Play
 * build leaves the ONE store plugin out exactly as it does on the command line.
 *
 *  - Applies the store profile to that build only (-ini overrides, icons and UserEngine.ini restored afterwards). DefaultEngine.ini and
 *    the applied store stay as they are: the script swaps the store sections for the run and restores them
 *  - bShipping = false: Development APK for device testing
 *  - bShipping = true: Shipping AAB for store upload. Runs the release check first (stops on errors), signs with the release key,
 *    packs game data into the bundle (stores take no OBB)
 *  - Output: Build/Packages/<Store>-<Configuration>/, script output in the Output Log (LogONEstorePackage)
 */
struct FONEstoreStorePackager
{
	static void Package(EONEstoreAndroidStore Store, bool bShipping);

	static bool IsPackaging();
};

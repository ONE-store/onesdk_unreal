// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "OneSdkSettings.h"

/**
 * Builds a store package from the editor.
 *
 * Package: one store's Android package - same as PackageAndroid.bat.
 *  - Applies the store profile to that build only (-ini overrides). The applied store and DefaultEngine.ini stay as they are
 *  - bShipping = false: Development APK for testing (debug signing settings)
 *  - bShipping = true: Shipping AAB for store upload. Runs the release check first (stops on errors), signs with the release key, packs game data into the bundle
 *  - Output: Build/Packages/<Flavor>-<Configuration>/
 *
 * PackageIos: the iOS app - same as PackageIOS.sh. Only on a Mac (CanPackageIos).
 *  - Writes the iOS store profile to the project first (DefaultEngine.ini and the app icons): iOS has one store, so it stays there
 *  - bShipping = false: Development app for a device. Output: Build/Packages/AppStore-Development/
 *  - bShipping = true: App Store build. Runs the release check first (stops on errors) and makes an .xcarchive in Xcode's archive library,
 *    to validate and upload from Xcode > Window > Organizer
 */
struct FOneSdkStorePackager
{
	static void Package(EOneSdkFlavor Flavor, bool bShipping);

	static void PackageIos(bool bShipping);

	/** iOS packaging runs Xcode, so it needs a Mac */
	static bool CanPackageIos();

	static bool IsPackaging();
};

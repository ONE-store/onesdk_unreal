// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "OneSdkSettings.h"

/**
 * Applies one store to the project. Shared by Apply Store and the Build buttons in Project Settings and by the OneSdkApplyStore commandlet.
 *
 *  - Sets Flavor (ONEsdk settings) and clears the Android build cache when it changes
 *  - Puts the store profile's package name, app name, signing keystore, alias, version code, version name and targetSdk into the Android settings
 *  - Copies the passwords in Config/UserEngine.ini [OneSdkSigning.<Store>] to the Android settings in UserEngine.ini
 *  - Makes icon.png in each resolution from the source icon and writes them to Build/Android/res
 */
struct FOneSdkStoreApplier
{
	/** Saves to the settings (ini) and writes the icons. Changes and problems go to OutLog, one per line */
	static bool Apply(EOneSdkFlavor Flavor, TArray<FString>& OutLog);

	/**
	 * Leaves DefaultEngine.ini alone, writes only the icons and UserEngine.ini (signing passwords, app name, version name), and returns the other values as RunUAT arguments (-ini:...)
	 * so they apply to that build only. The caller backs up the local files first and restores them after the build (BackupLocalFiles, RestoreLocalFiles).
	 * Values that may contain spaces or non-ASCII text are not passed as arguments: UAT passes them to UBT through cmd and a quoted -Target string.
	 */
	static bool BuildOverrideArgs(EOneSdkFlavor Flavor, FString& OutArgs, TArray<FString>& OutLog);

	/** Fields where the project settings differ from the store profile (readable names). Empty means the profile is applied */
	static TArray<FString> FindMismatches(EOneSdkFlavor Flavor);

	/** Deletes the Java files, Gradle settings and objects of the previous Flavor and the editor Makefile.bin */
	static void CleanAndroidBuildCache(TArray<FString>& OutLog);

	/** Whether the store section in Config/UserEngine.ini ([OneSdkSigning.<Store>]) has both KeyStorePassword and KeyPassword */
	static bool HasStoreSigningPasswords(EOneSdkFlavor Flavor);

	/** Name of the store's signing password section: OneSdkSigning.OneStore (also for All) or OneSdkSigning.GooglePlay */
	static FString SigningSectionName(EOneSdkFlavor Flavor);

	/** Adds missing store sections with empty values to Config/UserEngine.ini (creates the file if needed). Existing sections and values are left alone */
	static bool AddMissingSigningSections();

	/**
	 * Call before and after a build with BuildOverrideArgs. Copies the local files that build writes (passwords in Config/UserEngine.ini, icons in Build/Android/res)
	 * to Intermediate/OneSdkStoreBackup and restores them after the build, so building another store leaves the applied store as it was
	 */
	static void BackupLocalFiles();
	static void RestoreLocalFiles();

private:
	static bool WriteIcons(const FOneSdkStoreProfile& Profile, TArray<FString>& OutLog);
};

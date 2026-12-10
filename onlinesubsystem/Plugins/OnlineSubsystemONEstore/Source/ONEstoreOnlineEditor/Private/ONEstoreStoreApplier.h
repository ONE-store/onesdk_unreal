// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "ONEstoreAndroidStoreSwitcher.h"

struct FONEstoreStoreProfile;

/**
 * Applies one store to the project. Shared by Apply Store and the Build buttons in Project Settings,
 * the ONEstore.SwitchAndroidStore console command and the ONEstoreApplyStore commandlet.
 *
 *  - Wires the Android build to the store (FONEstoreAndroidStoreSwitcher: Config/Android/AndroidEngine.ini and the store flags)
 *  - Puts the store profile's package name, app name, signing keystore, alias, version code, version name and targetSdk into the Android settings
 *  - Copies the passwords in Config/UserEngine.ini [ONEstoreSigning.<Store>] to the Android settings section of UserEngine.ini
 *  - Makes icon.png in each resolution from the profile's source icon and writes them to Build/Android/res
 */
struct FONEstoreStoreApplier
{
	static const FONEstoreStoreProfile& GetProfile(EONEstoreAndroidStore Store);

	/** Saves to the settings (ini) and writes the icons. Changes and problems go to OutLog, one per line */
	static bool Apply(EONEstoreAndroidStore Store, TArray<FString>& OutLog);

	/**
	 * Leaves DefaultEngine.ini alone, writes only the icons and UserEngine.ini (signing passwords, app name, version name), and returns the
	 * other profile values as RunUAT arguments (-ini:...) so they apply to that build only. The caller backs up the local files first and
	 * restores them after the build (BackupLocalFiles, RestoreLocalFiles). Values that may contain spaces or non-ASCII text are not passed
	 * as arguments: UAT passes them to UBT through cmd and a quoted -Target string.
	 */
	static bool BuildOverrideArgs(EONEstoreAndroidStore Store, TArray<FString>& OutArgs, TArray<FString>& OutLog);

	/** Fields where the project differs from the store profile (readable names). Empty means the store and its profile are applied */
	static TArray<FString> FindMismatches(EONEstoreAndroidStore Store);

	/** Whether [ONEstoreSigning.<Store>] in Config/UserEngine.ini has both KeyStorePassword and KeyPassword */
	static bool HasStoreSigningPasswords(EONEstoreAndroidStore Store);

	/** True when Config/DefaultEngine.ini (committed) has a signing password value in the Android settings */
	static bool HasPasswordsInDefaultEngine();
	/** Empties signing password values in Config/DefaultEngine.ini (they belong in UserEngine.ini). Apply Store calls it */
	static void ClearPasswordsInDefaultEngine(TArray<FString>& OutLog);

	/** ONEstoreSigning.ONEstore or ONEstoreSigning.GooglePlay */
	static FString SigningSectionName(EONEstoreAndroidStore Store);

	/** Adds missing store sections with empty values to Config/UserEngine.ini (creates the file if needed). Existing values are left alone */
	static bool AddMissingSigningSections();

	/**
	 * Call before and after a build with BuildOverrideArgs. Copies the local files that build writes (Config/UserEngine.ini, the icons in
	 * Build/Android/res) to Intermediate/ONEstoreStoreBackup and restores them afterwards, so building another store leaves the applied one as it was
	 */
	static void BackupLocalFiles();
	static void RestoreLocalFiles();

private:
	static bool WriteIcons(const FONEstoreStoreProfile& Profile, TArray<FString>& OutLog);
};

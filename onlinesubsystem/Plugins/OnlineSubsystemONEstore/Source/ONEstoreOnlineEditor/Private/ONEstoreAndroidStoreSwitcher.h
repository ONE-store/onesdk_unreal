// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"

/** Which store the Android build is wired to. */
enum class EONEstoreAndroidStore : uint8
{
	Unknown,
	GooglePlay,
	ONEstore
};

/** What a switch did, for the UI and the log. */
struct FONEstoreStoreSwitchReport
{
	bool bSucceeded = false;
	TArray<FString> Changes;
	TArray<FString> Warnings;
	FString Error;
};

/**
 * Rewrites the project's Android platform config so the packaged build uses one store or the other.
 *
 * UBT (BILLING permission), every UPL (SDK dependencies, manifest) and the runtime all read
 * Config/Android/AndroidEngine.ini, so that single file decides the store. The switcher owns three
 * sections in it — [OnlineSubsystem], [OnlineSubsystemONEstore], [OnlineSubsystemGooglePlay.Store] —
 * and leaves everything else in the file untouched. It also writes the per-store variant files
 * (AndroidEngine.ONEstore.ini / AndroidEngine.GooglePlay.ini) that Scripts/PackageForStore.ps1
 * applies in CI, and flips the DefaultEngine.ini flags that only make sense for one store.
 */
class FONEstoreAndroidStoreSwitcher
{
public:
	static const TCHAR* StoreName(EONEstoreAndroidStore Store);

	static FString GetAndroidEngineIniPath();
	static FString GetVariantIniPath(EONEstoreAndroidStore Store);

	/** Reads DefaultPlatformService from Config/Android/AndroidEngine.ini. Absent == the engine default (GooglePlay). Cached for half a second */
	static EONEstoreAndroidStore DetectCurrentStore(FString* OutDetail = nullptr);

	/** Forgets the cached DetectCurrentStore result (after the ini was changed outside the switcher) */
	static void InvalidateCache();

	/** The managed block written for a store (also the content of the variant files). */
	static FString BuildManagedBlock(EONEstoreAndroidStore Store);

	/** Rewrites AndroidEngine.ini, the variant files and the DefaultEngine.ini flags. */
	static FONEstoreStoreSwitchReport SwitchTo(EONEstoreAndroidStore Store);

	/** Things that will break a build for the given store; empty when everything looks right. */
	static TArray<FString> Validate(EONEstoreAndroidStore Store);

private:
	static EONEstoreAndroidStore DetectCurrentStoreUncached(FString* OutDetail);

	/** Drops the managed sections and managed comment lines, keeping the rest of the file as-is. */
	static FString StripManagedContent(const FString& IniText);
	static bool WriteTextFile(const FString& Path, const FString& Text, FONEstoreStoreSwitchReport& Report);
	static bool IsManagedSection(const FString& SectionName);
};

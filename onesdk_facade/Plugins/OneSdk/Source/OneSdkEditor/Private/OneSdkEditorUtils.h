// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"

struct FImage;

/** Helpers shared by the Android store applier and the iOS (App Store) applier */
struct FOneSdkEditorUtils
{
	/**
	 * Sets or adds keys in one section of an ini file, leaving other lines, comments and the file's line endings as they are.
	 * Adds the section at the end if it is missing, and creates the file if needed (with CRLF line endings)
	 */
	static bool SetIniValues(const FString& Path, const FString& Section, const TArray<TPair<FString, FString>>& Values);

	/** Makes a Size x Size BGRA8 (sRGB) copy of a square image */
	static void ResizeIcon(const FImage& Source, int32 Size, FImage& OutResized);
};

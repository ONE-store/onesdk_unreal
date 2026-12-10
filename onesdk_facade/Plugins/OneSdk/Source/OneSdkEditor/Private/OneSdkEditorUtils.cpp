// Copyright One store Co., Ltd.

#include "OneSdkEditorUtils.h"
#include "ImageCore.h"
#include "Misc/FileHelper.h"
#include "Runtime/Launch/Resources/Version.h"

// FImageCore::ResizeImageAllocDest (filtered resize) was added in UE 5.4. Older engines fall back to the bilinear FImage::ResizeTo
#define ONESDK_HAS_RESIZE_IMAGE_ALLOC_DEST (ENGINE_MAJOR_VERSION > 5 || (ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 4))

bool FOneSdkEditorUtils::SetIniValues(const FString& Path, const FString& Section, const TArray<TPair<FString, FString>>& Values)
{
	// Keep the line endings of the file. A new file gets CRLF
	FString Original;
	FFileHelper::LoadFileToString(Original, *Path);
	const TCHAR* LineEnd = (Original.IsEmpty() || Original.Contains(TEXT("\r\n"))) ? TEXT("\r\n") : TEXT("\n");

	TArray<FString> Lines;
	FFileHelper::LoadFileToStringArray(Lines, *Path);

	const FString Header = FString::Printf(TEXT("[%s]"), *Section);
	int32 SectionStart = Lines.IndexOfByPredicate([&Header](const FString& Line) { return Line.TrimStartAndEnd() == Header; });
	if (SectionStart == INDEX_NONE)
	{
		if (Lines.Num() > 0 && !Lines.Last().TrimStartAndEnd().IsEmpty())
		{
			Lines.Add(FString());
		}
		SectionStart = Lines.Add(Header);
	}
	int32 SectionEnd = SectionStart + 1;
	while (SectionEnd < Lines.Num() && !Lines[SectionEnd].TrimStart().StartsWith(TEXT("[")))
	{
		++SectionEnd;
	}
	// New keys go after the last line of the section: before the blank lines that end it, and before comment lines right above the next
	// section header (they describe that section)
	int32 InsertAt = SectionEnd;
	while (SectionEnd < Lines.Num() && InsertAt > SectionStart + 1 && Lines[InsertAt - 1].TrimStart().StartsWith(TEXT(";")))
	{
		--InsertAt;
	}
	while (InsertAt > SectionStart + 1 && Lines[InsertAt - 1].TrimStartAndEnd().IsEmpty())
	{
		--InsertAt;
	}

	for (const TPair<FString, FString>& Value : Values)
	{
		// Quote values the parser would cut or change (// comments, leading or trailing spaces, quotes, braces, a trailing \)
		const FString& Raw = Value.Value;
		const bool bQuote = Raw.Contains(TEXT("//")) || Raw.StartsWith(TEXT(" ")) || Raw.EndsWith(TEXT(" ")) || Raw.StartsWith(TEXT("\""))
			|| Raw.EndsWith(TEXT("\\")) || Raw.Contains(TEXT("{")) || Raw.Contains(TEXT("}"));
		const FString Text = bQuote
			? FString::Printf(TEXT("%s=\"%s\""), *Value.Key, *Value.Value.ReplaceCharWithEscapedChar())
			: FString::Printf(TEXT("%s=%s"), *Value.Key, *Value.Value);
		const FString Prefix = Value.Key + TEXT("=");
		bool bReplaced = false;
		for (int32 Index = SectionStart + 1; Index < InsertAt; ++Index)
		{
			if (Lines[Index].TrimStart().StartsWith(Prefix))
			{
				Lines[Index] = Text;
				bReplaced = true;
			}
		}
		if (!bReplaced)
		{
			Lines.Insert(Text, InsertAt++);
		}
	}
	return FFileHelper::SaveStringToFile(FString::Join(Lines, LineEnd) + LineEnd, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}

void FOneSdkEditorUtils::ResizeIcon(const FImage& Source, int32 Size, FImage& OutResized)
{
#if ONESDK_HAS_RESIZE_IMAGE_ALLOC_DEST
	FImageCore::ResizeImageAllocDest(Source, OutResized, Size, Size, ERawImageFormat::BGRA8, EGammaSpace::sRGB);
#else
	Source.ResizeTo(OutResized, Size, Size, ERawImageFormat::BGRA8, EGammaSpace::sRGB);
#endif
}

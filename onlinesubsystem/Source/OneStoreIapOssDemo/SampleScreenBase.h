// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SampleScreenBase.generated.h"

class UButton;
class UHorizontalBox;
class UScrollBox;
class UTextBlock;
class UTexture2D;
class UUniformGridPanel;
class UVerticalBox;

/** Receives UButton::OnClicked (a dynamic delegate) and forwards it to a lambda; the screen keeps it alive. */
UCLASS()
class USampleClickProxy : public UObject
{
	GENERATED_BODY()

public:
	TFunction<void()> Handler;

	UFUNCTION()
	void Handle()
	{
		if (Handler)
		{
			Handler();
		}
	}
};

/**
 * Common frame for the sample screens - the widget tree is built in code (no Widget Blueprint),
 * same layout as the ONEsdk facade sample. Texts on the screen are FText (LOCTEXT, Korean source text), so a
 * localization target can translate them; log lines stay English.
 *
 *   background image
 *   ┌ top bar: [홈으로] title ············ [right area]
 *   │ body (scrolls): BuildContent stacks the sections
 *   └ log panel: 로그 ············ [복사] [공유]
 *
 * Other screens are pushed with OpenScreen; closing one (홈으로 / Android back) shows this screen again.
 */
UCLASS(Abstract)
class ONESTOREIAPOSSDEMO_API USampleScreenBase : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Shows ScreenClass and hides this screen until it closes. */
	USampleScreenBase* OpenScreen(TSubclassOf<USampleScreenBase> ScreenClass);

	void AddLog(const FString& Message);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	// --- filled in by the screens

	virtual FText GetScreenTitle() const { return FText::GetEmpty(); }
	/** Smaller second line under the title; empty for none. */
	virtual FText GetScreenSubtitle() const { return FText::GetEmpty(); }
	virtual bool HasBackButton() const { return true; }
	virtual void BuildTopBarRight(UHorizontalBox* TopBar) {}
	virtual void BuildContent(UVerticalBox* Content) {}

	/** 홈으로 / Android back - closes this screen and shows the one that opened it. */
	virtual void CloseScreen();

	// --- widget helpers

	/** Translucent panel with an accent bar, a title and a description; returns the inner vertical box. */
	UVerticalBox* AddSection(UVerticalBox* Parent, const FText& Title, const FText& Description, const FLinearColor& Accent);

	/** Two-column button grid. */
	UUniformGridPanel* AddButtonGrid(UVerticalBox* Parent);
	UButton* AddGridButton(UUniformGridPanel* Grid, const FText& Label, TFunction<void()> OnClick);

	/** Full-width large button. */
	UButton* AddWideButton(UVerticalBox* Parent, const FText& Label, TFunction<void()> OnClick);

	UTextBlock* AddText(UVerticalBox* Parent, const FText& Text, int32 FontSize, const FLinearColor& Color);

	UTextBlock* MakeText(const FText& Text, int32 FontSize, const FLinearColor& Color);
	UButton* MakeButton(const FText& Label, int32 FontSize, TFunction<void()> OnClick);
	void BindClick(UButton* Button, TFunction<void()> OnClick);
	/** Changes the label of a button made by MakeButton / AddGridButton / AddWideButton. */
	static void SetButtonLabel(UButton* Button, const FText& Label);

	static FSlateFontInfo Font(int32 Size);
	static UTexture2D* Texture(const TCHAR* Name);

	/** The screen that opened this one; shown again when this one closes. */
	TWeakObjectPtr<USampleScreenBase> ReturnTo;

private:
	void BuildTree();

	/** Small button for the log panel header (복사 / 공유). */
	void AddLogHeaderButton(UHorizontalBox* Header, const FText& Label, TFunction<void()> OnClick);

	FString GetLogForExport() const;
	/** 복사 - puts the whole log on the clipboard. */
	void CopyLog();
	/** 공유 - Android share sheet with the log as text/plain; copies instead on other platforms. */
	void ShareLog();

#if PLATFORM_ANDROID
	static bool ShareTextOnAndroid(const FString& Subject, const FString& Text);
#endif

	UPROPERTY()
	TArray<TObjectPtr<USampleClickProxy>> ClickProxies;

	UPROPERTY()
	TObjectPtr<UScrollBox> LogScroll;

	UPROPERTY()
	TObjectPtr<UTextBlock> LogText;

	TArray<FString> LogLines;
};

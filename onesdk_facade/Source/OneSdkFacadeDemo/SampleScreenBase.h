// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SampleScreenBase.generated.h"

class UButton;
class UHorizontalBox;
class UOverlay;
class UScrollBox;
class UTextBlock;
class UUniformGridPanel;
class UVerticalBox;

/** Small object that lets a lambda receive UButton::OnClicked (a dynamic delegate) - the screen holds it as a UPROPERTY */
UCLASS()
class USampleClickProxy : public UObject
{
	GENERATED_BODY()

public:
	TFunction<void()> Handler;

	/** The button whose click this receives - when the button is gone (product cell, notice popup) the proxy is cleaned up too */
	TWeakObjectPtr<UButton> Button;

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
 * Common frame of the sample screens - builds the widget tree in code (no Widget Blueprint).
 *
 *   background image
 *   ┌ top bar: [뒤로] title ············ [right area]
 *   │ body (scroll): BuildContent stacks the sections
 *   └ log panel: 로그 ············ [복사] [공유]
 *
 * Other screens are pushed with OpenScreen; closing one (뒤로 / Android back) shows this screen again.
 * USamplePurchaseSubsystem keeps the log, so all screens see the same record.
 */
UCLASS(Abstract)
class USampleScreenBase : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Shows Screen and hides this one - shown again when Screen closes */
	USampleScreenBase* OpenScreen(TSubclassOf<USampleScreenBase> ScreenClass);

	void AddLog(const FString& Message);

	/** Notice popup with one 확인 (OK) button - adds an "오류 코드: …" (error code) line when ErrorCode is given */
	void ShowNotice(const FString& Title, const FString& Message, const FString& ErrorCode = FString());

	/** Android back key - closes the notice popup if one is open, otherwise this screen. true if handled */
	bool HandleBack();

	/** The screen on top now - PlayerController passes the back key to it when the focus is outside the screens */
	static USampleScreenBase* GetTopScreen();

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	// ── Filled by the screens that derive from this ──

	virtual FString GetScreenTitle() const { return FString(); }
	virtual bool HasBackButton() const { return true; }
	virtual FString GetBackLabel() const { return TEXT("뒤로"); }
	virtual void BuildTopBarRight(UHorizontalBox* TopBar) {}
	virtual void BuildContent(UVerticalBox* Content) {}

	/** 뒤로 / Android back - closes this screen and shows the one that opened it */
	virtual void CloseScreen();

	// ── Making widgets ──

	/** Translucent panel with a title, a description and an accent bar - returns the vertical box inside */
	UVerticalBox* AddSection(UVerticalBox* Parent, const FString& Title, const FString& Description, const FLinearColor& Accent);

	/** Two-column button grid */
	UUniformGridPanel* AddButtonGrid(UVerticalBox* Parent);
	UButton* AddGridButton(UUniformGridPanel* Grid, const FString& Label, TFunction<void()> OnClick);

	/** Large button filling one row */
	UButton* AddWideButton(UVerticalBox* Parent, const FString& Label, TFunction<void()> OnClick);

	UTextBlock* AddText(UVerticalBox* Parent, const FString& Text, int32 FontSize, const FLinearColor& Color);

	UTextBlock* MakeText(const FString& Text, int32 FontSize, const FLinearColor& Color);
	UButton* MakeButton(const FString& Label, int32 FontSize, TFunction<void()> OnClick);
	void BindClick(UButton* Button, TFunction<void()> OnClick);

	/** Changes the text of a button made with MakeButton - for a button that shows a state, such as "수량: 2" */
	static void SetButtonLabel(UButton* Button, const FString& Label);

	static FSlateFontInfo Font(int32 Size);
	static UTexture2D* Texture(const TCHAR* Name);

	/** The screen that opened this one - shown again when this closes */
	TWeakObjectPtr<USampleScreenBase> ReturnTo;

private:
	void BuildTree();

	/** Small button for the log panel header (복사 / 공유 / 지우기) */
	void AddLogHeaderButton(UHorizontalBox* Header, const FString& Label, TFunction<void()> OnClick);

	void AppendLogLine(const FString& Line);
	void RefreshLogText();

	FString GetLogForExport() const;
	/** 복사 (copy) - puts the whole log on the clipboard */
	void CopyLog();
	/** 공유 (share) - passes the log as text to the system share sheet (Android share sheet, iOS share sheet); copies instead on other platforms */
	void ShareLog();
	/** 지우기 (clear) - clears the collected log. All screens see the same record, so the log panels of the other screens are cleared too */
	void ClearLog();
	/** Clears the log panel of this screen when the record was cleared */
	void OnLogCleared();

	void CloseNotice();

#if PLATFORM_ANDROID
	static bool ShareTextOnAndroid(const FString& Subject, const FString& Text);
#elif PLATFORM_IOS
	/** Shows the share sheet (UIActivityViewController) on the main thread */
	static void ShareTextOnIOS(const FString& Text);
#endif

	UPROPERTY()
	TArray<TObjectPtr<USampleClickProxy>> ClickProxies;

	UPROPERTY()
	TObjectPtr<UOverlay> RootOverlay;

	UPROPERTY()
	TObjectPtr<UWidget> NoticeWidget;

	UPROPERTY()
	TObjectPtr<UScrollBox> LogScroll;

	UPROPERTY()
	TObjectPtr<UTextBlock> LogText;

	TArray<FString> LogLines;
	FDelegateHandle LogHandle;

	static TWeakObjectPtr<USampleScreenBase> TopScreen;
};

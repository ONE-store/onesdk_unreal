// Copyright One store Co., Ltd.

#include "SampleScreenBase.h"
#include "SamplePurchaseSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SafeZone.h"
#include "Components/ScaleBox.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "HAL/PlatformApplicationMisc.h"
#include "InputCoreTypes.h"

#if PLATFORM_ANDROID
#include "Android/AndroidApplication.h"
#include "Android/AndroidJavaEnv.h"
#elif PLATFORM_IOS
#import <UIKit/UIKit.h>
#endif

namespace
{
	const FLinearColor TextWhite(1.f, 1.f, 1.f);
	const FLinearColor TextDim(0.78f, 0.80f, 0.92f);
	const FLinearColor ButtonText(0.08f, 0.08f, 0.14f);
	const FLinearColor PanelColor(0.02f, 0.02f, 0.10f, 0.50f);
	const FLinearColor LogPanelColor(0.f, 0.f, 0.04f, 0.62f);
	const FLinearColor DimColor(0.f, 0.f, 0.f, 0.62f);
	const FLinearColor NoticePanelColor(0.05f, 0.05f, 0.17f, 0.98f);
	const FLinearColor NoticeCodeColor(1.f, 0.82f, 0.35f);

	constexpr int32 MaxLogLines = 300;

	FSlateBrush BoxBrush(UTexture2D* Texture)
	{
		FSlateBrush Brush;
		Brush.SetResourceObject(Texture);
		Brush.ImageSize = FVector2D(64.f, 64.f);
		Brush.DrawAs = ESlateBrushDrawType::Box;
		Brush.Margin = FMargin(0.3f);
		return Brush;
	}

	FSlateChildSize Fill(float Value)
	{
		FSlateChildSize Size(ESlateSizeRule::Fill);
		Size.Value = Value;
		return Size;
	}
}

// ──────────────────────────────────────────────
// Shared resources - the engine default font and the sample textures (/Game/UI/Textures)
// ──────────────────────────────────────────────

FSlateFontInfo USampleScreenBase::Font(int32 Size)
{
	static TWeakObjectPtr<UFont> Cached;
	if (!Cached.IsValid())
	{
		// Engine default font. Korean glyphs missing from Roboto are drawn with its fallback font (DroidSansFallback)
		Cached = LoadObject<UFont>(nullptr, TEXT("/Engine/EngineFonts/Roboto.Roboto"));
	}
	return FSlateFontInfo(Cached.Get(), Size);
}

UTexture2D* USampleScreenBase::Texture(const TCHAR* Name)
{
	return LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/UI/Textures/%s.%s"), Name, Name));
}

// ──────────────────────────────────────────────
// Lifetime and navigation
// ──────────────────────────────────────────────

void USampleScreenBase::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIsFocusable(true);
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
}

TWeakObjectPtr<USampleScreenBase> USampleScreenBase::TopScreen;

USampleScreenBase* USampleScreenBase::GetTopScreen()
{
	return TopScreen.Get();
}

void USampleScreenBase::NativeConstruct()
{
	Super::NativeConstruct();
	TopScreen = this;
	SetKeyboardFocus();

	// The subsystem keeps the log - fill in the record so far and receive new lines
	if (USamplePurchaseSubsystem* Purchases = USamplePurchaseSubsystem::Get(this))
	{
		LogLines.Reset();
		for (const FString& Line : Purchases->GetLogHistory())
		{
			LogLines.Add(Line.Replace(TEXT("—"), TEXT("-")));
		}
		RefreshLogText();
		LogHandle = Purchases->OnLog.AddUObject(this, &USampleScreenBase::AppendLogLine);
		Purchases->OnLogCleared.AddUObject(this, &USampleScreenBase::OnLogCleared);
	}
}

void USampleScreenBase::NativeDestruct()
{
	if (USamplePurchaseSubsystem* Purchases = USamplePurchaseSubsystem::Get(this))
	{
		Purchases->OnLog.Remove(LogHandle);
		Purchases->OnLogCleared.RemoveAll(this);
	}
	Super::NativeDestruct();
}

FReply USampleScreenBase::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	// Escape is for seeing the same behavior in the editor (PIE)
	if ((InKeyEvent.GetKey() == EKeys::Android_Back || InKeyEvent.GetKey() == EKeys::Escape) && HandleBack())
	{
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

bool USampleScreenBase::HandleBack()
{
	if (NoticeWidget)
	{
		CloseNotice();
		return true;
	}
	if (ReturnTo.IsValid())
	{
		CloseScreen();
		return true;
	}
	return false;
}

USampleScreenBase* USampleScreenBase::OpenScreen(TSubclassOf<USampleScreenBase> ScreenClass)
{
	USampleScreenBase* Screen = CreateWidget<USampleScreenBase>(GetOwningPlayer(), ScreenClass);
	if (!Screen)
	{
		return nullptr;
	}
	Screen->ReturnTo = this;
	Screen->AddToViewport();
	SetVisibility(ESlateVisibility::Collapsed);
	return Screen;
}

void USampleScreenBase::CloseScreen()
{
	USampleScreenBase* Previous = ReturnTo.Get();
	if (Previous)
	{
		Previous->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		Previous->SetKeyboardFocus();
	}
	TopScreen = Previous;
	RemoveFromParent();
}

// ──────────────────────────────────────────────
// Widget tree
// ──────────────────────────────────────────────

void USampleScreenBase::BuildTree()
{
	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;
	RootOverlay = Root;

	// Background - fills the screen and crops the overflowing side
	UScaleBox* BackgroundScale = WidgetTree->ConstructWidget<UScaleBox>();
	BackgroundScale->SetStretch(EStretch::ScaleToFill);
	UImage* Background = WidgetTree->ConstructWidget<UImage>();
	Background->SetBrushFromTexture(Texture(TEXT("Background2")), true);
	BackgroundScale->SetContent(Background);
	if (UOverlaySlot* BackgroundSlot = Root->AddChildToOverlay(BackgroundScale))
	{
		BackgroundSlot->SetHorizontalAlignment(HAlign_Fill);
		BackgroundSlot->SetVerticalAlignment(VAlign_Fill);
	}

	USafeZone* SafeZone = WidgetTree->ConstructWidget<USafeZone>();
	if (UOverlaySlot* SafeSlot = Root->AddChildToOverlay(SafeZone))
	{
		SafeSlot->SetHorizontalAlignment(HAlign_Fill);
		SafeSlot->SetVerticalAlignment(VAlign_Fill);
	}

	UVerticalBox* Main = WidgetTree->ConstructWidget<UVerticalBox>();
	SafeZone->SetContent(Main);

	// Top bar
	UHorizontalBox* TopBar = WidgetTree->ConstructWidget<UHorizontalBox>();
	if (UVerticalBoxSlot* TopSlot = Main->AddChildToVerticalBox(TopBar))
	{
		TopSlot->SetPadding(FMargin(24.f, 20.f, 24.f, 12.f));
	}
	if (HasBackButton())
	{
		USizeBox* BackSize = WidgetTree->ConstructWidget<USizeBox>();
		BackSize->SetHeightOverride(72.f);
		BackSize->SetMinDesiredWidth(150.f);
		BackSize->SetContent(MakeButton(GetBackLabel(), 24, [this]() { CloseScreen(); }));
		if (UHorizontalBoxSlot* BackSlot = TopBar->AddChildToHorizontalBox(BackSize))
		{
			BackSlot->SetVerticalAlignment(VAlign_Center);
			BackSlot->SetPadding(FMargin(0.f, 0.f, 20.f, 0.f));
		}
	}
	UTextBlock* Title = MakeText(GetScreenTitle(), 34, TextWhite);
	if (UHorizontalBoxSlot* TitleSlot = TopBar->AddChildToHorizontalBox(Title))
	{
		TitleSlot->SetSize(Fill(1.f));
		TitleSlot->SetVerticalAlignment(VAlign_Center);
	}
	BuildTopBarRight(TopBar);

	// Body
	UScrollBox* ContentScroll = WidgetTree->ConstructWidget<UScrollBox>();
	if (UVerticalBoxSlot* ContentSlot = Main->AddChildToVerticalBox(ContentScroll))
	{
		ContentSlot->SetSize(Fill(1.f));
		ContentSlot->SetPadding(FMargin(24.f, 0.f));
	}
	UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>();
	ContentScroll->AddChild(Content);
	BuildContent(Content);

	// Log
	UBorder* LogPanel = WidgetTree->ConstructWidget<UBorder>();
	LogPanel->SetBrushColor(LogPanelColor);
	LogPanel->SetPadding(FMargin(16.f, 12.f));
	if (UVerticalBoxSlot* LogSlot = Main->AddChildToVerticalBox(LogPanel))
	{
		LogSlot->SetSize(Fill(0.55f));
		LogSlot->SetPadding(FMargin(24.f, 12.f, 24.f, 20.f));
	}
	UVerticalBox* LogStack = WidgetTree->ConstructWidget<UVerticalBox>();
	LogPanel->SetContent(LogStack);

	// Log header - title on the left; copy, share and clear on the right
	UHorizontalBox* LogHeader = WidgetTree->ConstructWidget<UHorizontalBox>();
	if (UVerticalBoxSlot* HeaderSlot = LogStack->AddChildToVerticalBox(LogHeader))
	{
		HeaderSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
	}
	if (UHorizontalBoxSlot* LabelSlot = LogHeader->AddChildToHorizontalBox(MakeText(TEXT("로그"), 20, TextDim)))
	{
		LabelSlot->SetSize(Fill(1.f));
		LabelSlot->SetVerticalAlignment(VAlign_Center);
	}
	AddLogHeaderButton(LogHeader, TEXT("복사"), [this]() { CopyLog(); });
	AddLogHeaderButton(LogHeader, TEXT("공유"), [this]() { ShareLog(); });
	AddLogHeaderButton(LogHeader, TEXT("지우기"), [this]() { ClearLog(); });

	LogScroll = WidgetTree->ConstructWidget<UScrollBox>();
	if (UVerticalBoxSlot* ScrollSlot = LogStack->AddChildToVerticalBox(LogScroll))
	{
		ScrollSlot->SetSize(Fill(1.f));
	}
	LogText = MakeText(FString(), 19, TextWhite);
	LogText->SetAutoWrapText(true);
	LogScroll->AddChild(LogText);
}

void USampleScreenBase::AddLogHeaderButton(UHorizontalBox* Header, const FString& Label, TFunction<void()> OnClick)
{
	USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>();
	Size->SetHeightOverride(52.f);
	Size->SetMinDesiredWidth(110.f);
	Size->SetContent(MakeButton(Label, 20, MoveTemp(OnClick)));
	if (UHorizontalBoxSlot* ButtonSlot = Header->AddChildToHorizontalBox(Size))
	{
		ButtonSlot->SetVerticalAlignment(VAlign_Center);
		ButtonSlot->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
	}
}

UVerticalBox* USampleScreenBase::AddSection(UVerticalBox* Parent, const FString& Title, const FString& Description, const FLinearColor& Accent)
{
	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>();
	Panel->SetBrushColor(PanelColor);
	Panel->SetPadding(FMargin(20.f, 16.f));
	if (UVerticalBoxSlot* PanelSlot = Parent->AddChildToVerticalBox(Panel))
	{
		PanelSlot->SetPadding(FMargin(0.f, 8.f));
	}

	UVerticalBox* Inner = WidgetTree->ConstructWidget<UVerticalBox>();
	Panel->SetContent(Inner);

	UHorizontalBox* Header = WidgetTree->ConstructWidget<UHorizontalBox>();
	Inner->AddChildToVerticalBox(Header);
	UBorder* Bar = WidgetTree->ConstructWidget<UBorder>();
	Bar->SetBrushColor(Accent);
	USizeBox* BarSize = WidgetTree->ConstructWidget<USizeBox>();
	BarSize->SetWidthOverride(8.f);
	BarSize->SetHeightOverride(36.f);
	BarSize->SetContent(Bar);
	if (UHorizontalBoxSlot* BarSlot = Header->AddChildToHorizontalBox(BarSize))
	{
		BarSlot->SetVerticalAlignment(VAlign_Center);
		BarSlot->SetPadding(FMargin(0.f, 0.f, 12.f, 0.f));
	}
	if (UHorizontalBoxSlot* TitleSlot = Header->AddChildToHorizontalBox(MakeText(Title, 28, TextWhite)))
	{
		TitleSlot->SetVerticalAlignment(VAlign_Center);
	}

	if (!Description.IsEmpty())
	{
		UTextBlock* Desc = MakeText(Description, 19, TextDim);
		Desc->SetAutoWrapText(true);
		if (UVerticalBoxSlot* DescSlot = Inner->AddChildToVerticalBox(Desc))
		{
			DescSlot->SetPadding(FMargin(0.f, 6.f, 0.f, 4.f));
		}
	}
	return Inner;
}

UUniformGridPanel* USampleScreenBase::AddButtonGrid(UVerticalBox* Parent)
{
	UUniformGridPanel* Grid = WidgetTree->ConstructWidget<UUniformGridPanel>();
	Grid->SetSlotPadding(FMargin(6.f));
	if (UVerticalBoxSlot* GridSlot = Parent->AddChildToVerticalBox(Grid))
	{
		GridSlot->SetPadding(FMargin(-6.f, 6.f));
	}
	return Grid;
}

UButton* USampleScreenBase::AddGridButton(UUniformGridPanel* Grid, const FString& Label, TFunction<void()> OnClick)
{
	const int32 Index = Grid->GetChildrenCount();
	UButton* Button = MakeButton(Label, 22, MoveTemp(OnClick));
	USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>();
	Size->SetHeightOverride(84.f);
	Size->SetContent(Button);
	if (UUniformGridSlot* GridSlot = Grid->AddChildToUniformGrid(Size, Index / 2, Index % 2))
	{
		GridSlot->SetHorizontalAlignment(HAlign_Fill);
		GridSlot->SetVerticalAlignment(VAlign_Fill);
	}
	return Button;
}

UButton* USampleScreenBase::AddWideButton(UVerticalBox* Parent, const FString& Label, TFunction<void()> OnClick)
{
	UButton* Button = MakeButton(Label, 28, MoveTemp(OnClick));
	USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>();
	Size->SetHeightOverride(104.f);
	Size->SetContent(Button);
	if (UVerticalBoxSlot* ButtonSlot = Parent->AddChildToVerticalBox(Size))
	{
		ButtonSlot->SetPadding(FMargin(0.f, 8.f));
	}
	return Button;
}

UTextBlock* USampleScreenBase::AddText(UVerticalBox* Parent, const FString& Text, int32 FontSize, const FLinearColor& Color)
{
	UTextBlock* Block = MakeText(Text, FontSize, Color);
	Block->SetAutoWrapText(true);
	if (UVerticalBoxSlot* TextSlot = Parent->AddChildToVerticalBox(Block))
	{
		TextSlot->SetPadding(FMargin(0.f, 4.f));
	}
	return Block;
}

UTextBlock* USampleScreenBase::MakeText(const FString& Text, int32 FontSize, const FLinearColor& Color)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>();
	Block->SetFont(Font(FontSize));
	Block->SetColorAndOpacity(FSlateColor(Color));
	Block->SetText(FText::FromString(Text));
	return Block;
}

UButton* USampleScreenBase::MakeButton(const FString& Label, int32 FontSize, TFunction<void()> OnClick)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>();

	// The buttons are inside a scroll area - with the default (DownAndUp) a button captures the touch as soon as it is pressed, so a drag that starts on a button does not scroll.
	// With "click only on a precise press and release", a touch that moves goes on to the scroll area
	Button->SetTouchMethod(EButtonTouchMethod::PreciseTap);
	Button->SetClickMethod(EButtonClickMethod::PreciseClick);

	// White button textures
	FButtonStyle Style;
	Style.SetNormal(BoxBrush(Texture(TEXT("whiteNormal"))));
	Style.SetHovered(BoxBrush(Texture(TEXT("whiteNormal"))));
	Style.SetPressed(BoxBrush(Texture(TEXT("whiteDown"))));
	Style.SetDisabled(BoxBrush(Texture(TEXT("disabled"))));
	Style.SetNormalPadding(FMargin(12.f, 6.f));
	Style.SetPressedPadding(FMargin(12.f, 8.f, 12.f, 4.f));
	Button->SetStyle(Style);

	UTextBlock* Text = MakeText(Label, FontSize, ButtonText);
	Text->SetJustification(ETextJustify::Center);
	Button->SetContent(Text);

	BindClick(Button, MoveTemp(OnClick));
	return Button;
}

void USampleScreenBase::BindClick(UButton* Button, TFunction<void()> OnClick)
{
	// Clean up the proxies whose button is gone (product cells made again or a notice popup closed)
	ClickProxies.RemoveAll([](const TObjectPtr<USampleClickProxy>& Old) { return !Old || !Old->Button.IsValid(); });

	USampleClickProxy* Proxy = NewObject<USampleClickProxy>(this);
	Proxy->Handler = MoveTemp(OnClick);
	Proxy->Button = Button;
	Button->OnClicked.AddDynamic(Proxy, &USampleClickProxy::Handle);
	ClickProxies.Add(Proxy);
}

void USampleScreenBase::SetButtonLabel(UButton* Button, const FString& Label)
{
	if (UTextBlock* Text = Button ? Cast<UTextBlock>(Button->GetContent()) : nullptr)
	{
		Text->SetText(FText::FromString(Label));
	}
}

void USampleScreenBase::AddLog(const FString& Message)
{
	// The subsystem records it and returns it to every screen through OnLog (AppendLogLine)
	if (USamplePurchaseSubsystem* Purchases = USamplePurchaseSubsystem::Get(this))
	{
		Purchases->Log(Message);
	}
	else
	{
		AppendLogLine(Message);
	}
}

void USampleScreenBase::AppendLogLine(const FString& Line)
{
	LogLines.Add(Line);
	if (LogLines.Num() > MaxLogLines)
	{
		LogLines.RemoveAt(0, LogLines.Num() - MaxLogLines);
	}
	RefreshLogText();
}

void USampleScreenBase::ClearLog()
{
	// The record is in the subsystem - clearing it there clears the log panel of every screen through OnLogCleared
	if (USamplePurchaseSubsystem* Purchases = USamplePurchaseSubsystem::Get(this))
	{
		Purchases->ClearLog();
	}
	else
	{
		OnLogCleared();
	}
}

void USampleScreenBase::OnLogCleared()
{
	LogLines.Reset();
	RefreshLogText();
}

void USampleScreenBase::RefreshLogText()
{
	if (LogText)
	{
		LogText->SetText(FText::FromString(FString::Join(LogLines, TEXT("\n"))));
	}
	if (LogScroll)
	{
		LogScroll->ScrollToEnd();
	}
}

// ──────────────────────────────────────────────
// Notice popup
// ──────────────────────────────────────────────

void USampleScreenBase::ShowNotice(const FString& Title, const FString& Message, const FString& ErrorCode)
{
	CloseNotice();
	if (!RootOverlay)
	{
		return;
	}

	// A dark layer over the whole screen - blocks touches on the screen below
	UBorder* Dim = WidgetTree->ConstructWidget<UBorder>();
	Dim->SetBrushColor(DimColor);
	Dim->SetPadding(FMargin(48.f));
	Dim->SetHorizontalAlignment(HAlign_Center);
	Dim->SetVerticalAlignment(VAlign_Center);

	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>();
	Panel->SetBrushColor(NoticePanelColor);
	Panel->SetPadding(FMargin(32.f, 28.f));
	USizeBox* PanelSize = WidgetTree->ConstructWidget<USizeBox>();
	PanelSize->SetWidthOverride(820.f);
	PanelSize->SetContent(Panel);
	Dim->SetContent(PanelSize);

	UVerticalBox* Stack = WidgetTree->ConstructWidget<UVerticalBox>();
	Panel->SetContent(Stack);

	Stack->AddChildToVerticalBox(MakeText(Title, 30, TextWhite));

	UTextBlock* Body = MakeText(Message, 24, TextDim);
	Body->SetAutoWrapText(true);
	if (UVerticalBoxSlot* BodySlot = Stack->AddChildToVerticalBox(Body))
	{
		BodySlot->SetPadding(FMargin(0.f, 16.f, 0.f, 0.f));
	}

	if (!ErrorCode.IsEmpty())
	{
		// The code to quote in a support inquiry - customer support finds the cause with this value
		UTextBlock* Code = MakeText(FString::Printf(TEXT("오류 코드: %s"), *ErrorCode), 24, NoticeCodeColor);
		if (UVerticalBoxSlot* CodeSlot = Stack->AddChildToVerticalBox(Code))
		{
			CodeSlot->SetPadding(FMargin(0.f, 14.f, 0.f, 0.f));
		}
	}

	USizeBox* ButtonSize = WidgetTree->ConstructWidget<USizeBox>();
	ButtonSize->SetHeightOverride(84.f);
	ButtonSize->SetContent(MakeButton(TEXT("확인"), 24, [this]() { CloseNotice(); }));
	if (UVerticalBoxSlot* ButtonSlot = Stack->AddChildToVerticalBox(ButtonSize))
	{
		ButtonSlot->SetPadding(FMargin(0.f, 24.f, 0.f, 0.f));
	}

	if (UOverlaySlot* DimSlot = RootOverlay->AddChildToOverlay(Dim))
	{
		DimSlot->SetHorizontalAlignment(HAlign_Fill);
		DimSlot->SetVerticalAlignment(VAlign_Fill);
	}
	NoticeWidget = Dim;
}

void USampleScreenBase::CloseNotice()
{
	if (NoticeWidget)
	{
		NoticeWidget->RemoveFromParent();
		NoticeWidget = nullptr;
		SetKeyboardFocus();
	}
}

// ──────────────────────────────────────────────
// Copying and sharing the log
// ──────────────────────────────────────────────

FString USampleScreenBase::GetLogForExport() const
{
	return FString::Join(LogLines, TEXT("\n"));
}

void USampleScreenBase::CopyLog()
{
	if (LogLines.IsEmpty())
	{
		AddLog(TEXT("[Log] Nothing to copy."));
		return;
	}
	const int32 LineCount = LogLines.Num();
	FPlatformApplicationMisc::ClipboardCopy(*GetLogForExport());
	AddLog(FString::Printf(TEXT("[Log] Copied %d lines to the clipboard."), LineCount));
}

void USampleScreenBase::ShareLog()
{
	if (LogLines.IsEmpty())
	{
		AddLog(TEXT("[Log] Nothing to share."));
		return;
	}
#if PLATFORM_ANDROID
	if (ShareTextOnAndroid(GetScreenTitle(), GetLogForExport()))
	{
		AddLog(TEXT("[Log] Opened the Android share sheet."));
	}
	else
	{
		AddLog(TEXT("[Log] Could not open the Android share sheet."));
	}
#elif PLATFORM_IOS
	ShareTextOnIOS(GetLogForExport());
	AddLog(TEXT("[Log] Opened the iOS share sheet."));
#else
	// A platform where the system share sheet is not wired up - copy instead
	CopyLog();
	AddLog(TEXT("[Log] Share opens the system share sheet on Android and iOS; copied instead on this platform."));
#endif
}

#if PLATFORM_IOS
void USampleScreenBase::ShareTextOnIOS(const FString& Text)
{
	// The block runs after this function returns - capture a copy, not a reference
	const FString TextCopy = Text;

	// UIKit only on the main thread - hand over from the game thread
	dispatch_async(dispatch_get_main_queue(), ^
	{
		// The view controller that is on screen now - follow from the root of the key window to the topmost presented one
		UIViewController* Presenter = nil;
		for (UIScene* Scene in UIApplication.sharedApplication.connectedScenes)
		{
			if (![Scene isKindOfClass:[UIWindowScene class]])
			{
				continue;
			}
			for (UIWindow* Window in ((UIWindowScene*)Scene).windows)
			{
				if (Window.rootViewController != nil && (Presenter == nil || Window.isKeyWindow))
				{
					Presenter = Window.rootViewController;
				}
			}
		}
		while (Presenter.presentedViewController != nil)
		{
			Presenter = Presenter.presentedViewController;
		}
		if (Presenter == nil)
		{
			NSLog(@"[Log] No view controller to present the share sheet.");
			return;
		}

		UIActivityViewController* Sheet = [[[UIActivityViewController alloc]
			initWithActivityItems:@[ TextCopy.GetNSString() ] applicationActivities:nil] autorelease];

		// On iPad the share sheet is a popover - it throws without an anchor. Show it at the center of the screen without an arrow
		UIPopoverPresentationController* Popover = Sheet.popoverPresentationController;
		if (Popover != nil)
		{
			const CGRect Bounds = Presenter.view.bounds;
			Popover.sourceView = Presenter.view;
			Popover.sourceRect = CGRectMake(CGRectGetMidX(Bounds), CGRectGetMidY(Bounds), 1.0, 1.0);
			Popover.permittedArrowDirections = (UIPopoverArrowDirection)0;
		}
		[Presenter presentViewController:Sheet animated:YES completion:nil];
	});
}
#endif

#if PLATFORM_ANDROID
bool USampleScreenBase::ShareTextOnAndroid(const FString& Subject, const FString& Text)
{
	JNIEnv* Env = FAndroidApplication::GetJavaEnv();
	jobject Activity = FAndroidApplication::GetGameActivityThis();
	if (!Env || !Activity)
	{
		return false;
	}

	// new Intent(ACTION_SEND).setType("text/plain").putExtra(EXTRA_SUBJECT/EXTRA_TEXT) → Intent.createChooser → startActivity
	jclass IntentClass = Env->FindClass("android/content/Intent");
	jmethodID IntentCtor = Env->GetMethodID(IntentClass, "<init>", "(Ljava/lang/String;)V");
	jmethodID SetType = Env->GetMethodID(IntentClass, "setType", "(Ljava/lang/String;)Landroid/content/Intent;");
	jmethodID PutExtra = Env->GetMethodID(IntentClass, "putExtra", "(Ljava/lang/String;Ljava/lang/String;)Landroid/content/Intent;");
	jmethodID CreateChooser = Env->GetStaticMethodID(IntentClass, "createChooser", "(Landroid/content/Intent;Ljava/lang/CharSequence;)Landroid/content/Intent;");
	jclass ActivityClass = Env->GetObjectClass(Activity);
	jmethodID StartActivity = Env->GetMethodID(ActivityClass, "startActivity", "(Landroid/content/Intent;)V");

	auto Str = [Env](const FString& Value) { return FJavaHelper::ToJavaString(Env, Value); };
	auto Discard = [Env](jobject Object) { if (Object) { Env->DeleteLocalRef(Object); } };

	jobject Intent = Env->NewObject(IntentClass, IntentCtor, *Str(TEXT("android.intent.action.SEND")));
	Discard(Env->CallObjectMethod(Intent, SetType, *Str(TEXT("text/plain"))));
	Discard(Env->CallObjectMethod(Intent, PutExtra, *Str(TEXT("android.intent.extra.SUBJECT")), *Str(Subject)));
	Discard(Env->CallObjectMethod(Intent, PutExtra, *Str(TEXT("android.intent.extra.TEXT")), *Str(Text)));
	jobject Chooser = Env->CallStaticObjectMethod(IntentClass, CreateChooser, Intent, *Str(TEXT("로그 공유")));
	Env->CallVoidMethod(Activity, StartActivity, Chooser);

	const bool bFailed = Env->ExceptionCheck();
	if (bFailed)
	{
		Env->ExceptionDescribe();
		Env->ExceptionClear();
	}
	Discard(Chooser);
	Discard(Intent);
	Discard(ActivityClass);
	Discard(IntentClass);
	return !bFailed;
}
#endif

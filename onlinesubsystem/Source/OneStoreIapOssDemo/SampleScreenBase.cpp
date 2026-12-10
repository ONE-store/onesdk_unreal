// Copyright One store Co., Ltd.

#include "SampleScreenBase.h"
#include "OneStoreIapOssDemo.h"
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
#endif

#define LOCTEXT_NAMESPACE "SampleScreenBase"

namespace
{
	const FLinearColor TextWhite(1.f, 1.f, 1.f);
	const FLinearColor TextDim(0.78f, 0.80f, 0.92f);
	const FLinearColor ButtonText(0.08f, 0.08f, 0.14f);
	const FLinearColor PanelColor(0.02f, 0.02f, 0.10f, 0.50f);
	const FLinearColor LogPanelColor(0.f, 0.f, 0.04f, 0.62f);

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

// ---------------------------------------------------------------- shared resources (the engine's default font, sample textures in /Game/UI/Textures)

FSlateFontInfo USampleScreenBase::Font(int32 Size)
{
	static TWeakObjectPtr<UFont> Cached;
	if (!Cached.IsValid())
	{
		// The engine's default font. Korean, which Roboto does not have, is drawn with its fallback font (DroidSansFallback)
		Cached = LoadObject<UFont>(nullptr, TEXT("/Engine/EngineFonts/Roboto.Roboto"));
	}
	return FSlateFontInfo(Cached.Get(), Size);
}

UTexture2D* USampleScreenBase::Texture(const TCHAR* Name)
{
	return LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/UI/Textures/%s.%s"), Name, Name));
}

// ---------------------------------------------------------------- lifecycle / navigation

void USampleScreenBase::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIsFocusable(true);
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
}

void USampleScreenBase::NativeConstruct()
{
	Super::NativeConstruct();
	SetKeyboardFocus();
}

FReply USampleScreenBase::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Android_Back && ReturnTo.IsValid())
	{
		CloseScreen();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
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
	if (USampleScreenBase* Previous = ReturnTo.Get())
	{
		Previous->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		Previous->SetKeyboardFocus();
	}
	RemoveFromParent();
}

// ---------------------------------------------------------------- widget tree

void USampleScreenBase::BuildTree()
{
	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	// Background - fills the screen, the overflow is cropped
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
		BackSize->SetContent(MakeButton(LOCTEXT("Back", "홈으로"), 24, [this]() { CloseScreen(); }));
		if (UHorizontalBoxSlot* BackSlot = TopBar->AddChildToHorizontalBox(BackSize))
		{
			BackSlot->SetVerticalAlignment(VAlign_Center);
			BackSlot->SetPadding(FMargin(0.f, 0.f, 20.f, 0.f));
		}
	}
	UVerticalBox* TitleStack = WidgetTree->ConstructWidget<UVerticalBox>();
	TitleStack->AddChildToVerticalBox(MakeText(GetScreenTitle(), 34, TextWhite));
	const FText Subtitle = GetScreenSubtitle();
	if (!Subtitle.IsEmpty())
	{
		if (UVerticalBoxSlot* SubtitleSlot = TitleStack->AddChildToVerticalBox(MakeText(Subtitle, 20, TextDim)))
		{
			SubtitleSlot->SetPadding(FMargin(0.f, 2.f, 0.f, 0.f));
		}
	}
	if (UHorizontalBoxSlot* TitleSlot = TopBar->AddChildToHorizontalBox(TitleStack))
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

	// Log header: label on the left, copy / share on the right
	UHorizontalBox* LogHeader = WidgetTree->ConstructWidget<UHorizontalBox>();
	if (UVerticalBoxSlot* HeaderSlot = LogStack->AddChildToVerticalBox(LogHeader))
	{
		HeaderSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
	}
	if (UHorizontalBoxSlot* LabelSlot = LogHeader->AddChildToHorizontalBox(MakeText(LOCTEXT("Log", "로그"), 20, TextDim)))
	{
		LabelSlot->SetSize(Fill(1.f));
		LabelSlot->SetVerticalAlignment(VAlign_Center);
	}
	AddLogHeaderButton(LogHeader, LOCTEXT("CopyLog", "복사"), [this]() { CopyLog(); });
	AddLogHeaderButton(LogHeader, LOCTEXT("ShareLog", "공유"), [this]() { ShareLog(); });

	LogScroll = WidgetTree->ConstructWidget<UScrollBox>();
	if (UVerticalBoxSlot* ScrollSlot = LogStack->AddChildToVerticalBox(LogScroll))
	{
		ScrollSlot->SetSize(Fill(1.f));
	}
	LogText = MakeText(FText::GetEmpty(), 19, TextWhite);
	LogText->SetAutoWrapText(true);
	LogScroll->AddChild(LogText);
}

void USampleScreenBase::AddLogHeaderButton(UHorizontalBox* Header, const FText& Label, TFunction<void()> OnClick)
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

UVerticalBox* USampleScreenBase::AddSection(UVerticalBox* Parent, const FText& Title, const FText& Description, const FLinearColor& Accent)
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

UButton* USampleScreenBase::AddGridButton(UUniformGridPanel* Grid, const FText& Label, TFunction<void()> OnClick)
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

UButton* USampleScreenBase::AddWideButton(UVerticalBox* Parent, const FText& Label, TFunction<void()> OnClick)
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

UTextBlock* USampleScreenBase::AddText(UVerticalBox* Parent, const FText& Text, int32 FontSize, const FLinearColor& Color)
{
	UTextBlock* Block = MakeText(Text, FontSize, Color);
	Block->SetAutoWrapText(true);
	if (UVerticalBoxSlot* TextSlot = Parent->AddChildToVerticalBox(Block))
	{
		TextSlot->SetPadding(FMargin(0.f, 4.f));
	}
	return Block;
}

UTextBlock* USampleScreenBase::MakeText(const FText& Text, int32 FontSize, const FLinearColor& Color)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>();
	Block->SetFont(Font(FontSize));
	Block->SetColorAndOpacity(FSlateColor(Color));
	Block->SetText(Text);
	return Block;
}

UButton* USampleScreenBase::MakeButton(const FText& Label, int32 FontSize, TFunction<void()> OnClick)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>();

	// Same white button textures as the original sample buttons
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
	USampleClickProxy* Proxy = NewObject<USampleClickProxy>(this);
	Proxy->Handler = MoveTemp(OnClick);
	Button->OnClicked.AddDynamic(Proxy, &USampleClickProxy::Handle);
	ClickProxies.Add(Proxy);
}

void USampleScreenBase::SetButtonLabel(UButton* Button, const FText& Label)
{
	if (UTextBlock* Text = Button ? Cast<UTextBlock>(Button->GetContent()) : nullptr)
	{
		Text->SetText(Label);
	}
}

void USampleScreenBase::AddLog(const FString& Message)
{
	UE_LOG(LogONEstoreSample, Log, TEXT("%s: %s"), *GetClass()->GetName(), *Message);

	LogLines.Add(Message);
	if (LogLines.Num() > MaxLogLines)
	{
		LogLines.RemoveAt(0, LogLines.Num() - MaxLogLines);
	}
	if (LogText)
	{
		LogText->SetText(FText::FromString(FString::Join(LogLines, TEXT("\n"))));
	}
	if (LogScroll)
	{
		LogScroll->ScrollToEnd();
	}
}

// ---------------------------------------------------------------- log copy / share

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
	if (ShareTextOnAndroid(GetScreenTitle().ToString(), GetLogForExport()))
	{
		AddLog(TEXT("[Log] Opened the Android share sheet."));
	}
	else
	{
		AddLog(TEXT("[Log] Could not open the Android share sheet."));
	}
#else
	// No system share sheet outside Android - copy instead
	CopyLog();
	AddLog(TEXT("[Log] Share opens the Android share sheet; copied instead on this platform."));
#endif
}

#if PLATFORM_ANDROID
bool USampleScreenBase::ShareTextOnAndroid(const FString& Subject, const FString& Text)
{
	JNIEnv* Env = FAndroidApplication::GetJavaEnv();
	jobject Activity = FAndroidApplication::GetGameActivityThis();
	if (!Env || !Activity)
	{
		return false;
	}

	// new Intent(ACTION_SEND).setType("text/plain").putExtra(EXTRA_SUBJECT/EXTRA_TEXT) -> Intent.createChooser -> startActivity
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
	jobject Chooser = Env->CallStaticObjectMethod(IntentClass, CreateChooser, Intent, *Str(LOCTEXT("ShareChooserTitle", "로그 공유").ToString()));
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

#undef LOCTEXT_NAMESPACE

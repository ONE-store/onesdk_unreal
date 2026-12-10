// Copyright One store Co., Ltd.

#include "StoreTestScreenBase.h"
#include "OneSdkSettings.h"
#include "SamplePurchaseSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Dom/JsonObject.h"
#include "Engine/Texture2D.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
	const FLinearColor CommonAccent(0.55f, 0.62f, 1.f);
	const FLinearColor OptionAccent(0.45f, 0.85f, 0.80f);
	const FLinearColor LabelColor(1.f, 1.f, 1.f);
	const FLinearColor NoticeColor(1.f, 0.82f, 0.35f);

	// Text colors on a product cell (white panel)
	const FLinearColor CellTitleColor(0.08f, 0.08f, 0.14f);
	const FLinearColor CellPriceColor = FLinearColor::FromSRGBColor(FColor(0xC6, 0x50, 0x00));
	const FLinearColor CellTermsColor(0.30f, 0.32f, 0.42f);

	const int32 QuantitySteps[] = { 1, 2, 3, 5, 10 };

	/** Detailed SDK log - starts from the project setting and is changed with the button (applies to the whole SDK) */
	TOptional<bool> SdkDebugLog;

	FString OnOff(bool bOn)
	{
		return bOn ? TEXT("켬") : TEXT("끔");
	}

	/** ISO 8601 period ("P1M", "P7D") → "1개월", "7일". An unknown format is returned as is */
	FString FormatPeriod(const FString& Period)
	{
		if (Period.Len() < 3 || Period[0] != TEXT('P') || !Period.Mid(1, Period.Len() - 2).IsNumeric())
		{
			return Period;
		}
		const int32 Count = FCString::Atoi(*Period.Mid(1, Period.Len() - 2));
		switch (Period[Period.Len() - 1])
		{
		case TEXT('D'): return FString::Printf(TEXT("%d일"), Count);
		case TEXT('W'): return FString::Printf(TEXT("%d주"), Count);
		case TEXT('M'): return FString::Printf(TEXT("%d개월"), Count);
		case TEXT('Y'): return FString::Printf(TEXT("%d년"), Count);
		default:        return Period;
		}
	}

	/** Billing period - "월", "3개월" */
	FString FormatBillingUnit(const FString& Period)
	{
		if (Period == TEXT("P1W")) return TEXT("주");
		if (Period == TEXT("P1M")) return TEXT("월");
		if (Period == TEXT("P1Y")) return TEXT("년");
		return FormatPeriod(Period);
	}

	FString FormatAmount(const FString& Formatted, int64 Micros, const FString& CurrencyCode)
	{
		FString Price = Formatted;
		if ((Price.IsEmpty() || Price.IsNumeric()) && Micros > 0)
		{
			// When there is no display string or only a number comes (ONE store sends "12100"), add thousands separators and the currency
			Price = FText::AsNumber(Micros / 1'000'000LL).ToString();
			if (CurrencyCode == TEXT("KRW"))
			{
				Price += TEXT("원");
			}
			else if (!CurrencyCode.IsEmpty())
			{
				Price = CurrencyCode + TEXT(" ") + Price;
			}
		}
		return Price;
	}

	/** "10,890원 / 월" */
	FString FormatPrice(const FOneSdkProductDetails& Product)
	{
		const FString Price = FormatAmount(Product.FormattedPrice, Product.PriceMicros, Product.CurrencyCode);
		if (Price.IsEmpty() || !Product.bHasSubscription || Product.Subscription.BillingPeriod.IsEmpty())
		{
			return Price;
		}
		return FString::Printf(TEXT("%s / %s"), *Price, *FormatBillingUnit(Product.Subscription.BillingPeriod));
	}
}

// ──────────────────────────────────────────────
// Screen
// ──────────────────────────────────────────────

void UStoreTestScreenBase::NativeConstruct()
{
	Super::NativeConstruct();

	USamplePurchaseSubsystem* Purchases = GetPurchases();
	if (!Purchases)
	{
		return;
	}
	Purchases->OnStateChanged.AddUObject(this, &UStoreTestScreenBase::UpdateButtonStates);
	Purchases->OnProductsChanged.AddUObject(this, &UStoreTestScreenBase::RebuildProductCells);
	Purchases->OnGoldChanged.AddUObject(this, &UStoreTestScreenBase::UpdateGoldDisplay);
	Purchases->OnNotice.AddUObject(this, &UStoreTestScreenBase::OnNotice);

	UpdateGoldDisplay(Purchases->GetGold());
	RebuildProductCells();
	UpdateButtonStates();

	if (!IsStoreIncluded())
	{
		AddLog(FString::Printf(TEXT("[Notice] %s is not in this build (platform or Flavor) - nothing to test here."), *StoreName()));
	}
	else if (!IsStoreActive())
	{
		// With both adapters in the build, ONEsdk core uses one of them in a run - the ONE store one
		AddLog(FString::Printf(TEXT("[Notice] ONEsdk uses another store adapter in this run - build with only %s to test it."), *StoreName()));
	}
	else if (!Purchases->IsConnected() && !Purchases->IsBusy())
	{
		Purchases->Connect(); // If the connection failed at app start, try again on entering the screen
	}
}

void UStoreTestScreenBase::NativeDestruct()
{
	if (USamplePurchaseSubsystem* Purchases = GetPurchases())
	{
		Purchases->OnStateChanged.RemoveAll(this);
		Purchases->OnProductsChanged.RemoveAll(this);
		Purchases->OnGoldChanged.RemoveAll(this);
		Purchases->OnNotice.RemoveAll(this);
	}
	// Disconnect is not called here - only when purchases are not used any more (app exit)
	Super::NativeDestruct();
}

void UStoreTestScreenBase::BuildTopBarRight(UHorizontalBox* TopBar)
{
	UImage* Coin = WidgetTree->ConstructWidget<UImage>();
	Coin->SetBrushFromTexture(Texture(TEXT("Coin")), false);
	USizeBox* CoinSize = WidgetTree->ConstructWidget<USizeBox>();
	CoinSize->SetWidthOverride(36.f);
	CoinSize->SetHeightOverride(36.f);
	CoinSize->SetContent(Coin);
	if (UHorizontalBoxSlot* CoinSlot = TopBar->AddChildToHorizontalBox(CoinSize))
	{
		CoinSlot->SetVerticalAlignment(VAlign_Center);
		CoinSlot->SetPadding(FMargin(12.f, 0.f, 8.f, 0.f));
	}
	TextBlock_Gold = MakeText(TEXT("0"), 28, LabelColor);
	if (UHorizontalBoxSlot* GoldSlot = TopBar->AddChildToHorizontalBox(TextBlock_Gold))
	{
		GoldSlot->SetVerticalAlignment(VAlign_Center);
	}
}

void UStoreTestScreenBase::BuildContent(UVerticalBox* Content)
{
	USamplePurchaseSubsystem* Purchases = GetPurchases();

	if (!IsStoreIncluded())
	{
		// The store is decided at build time - the Flavor on Android, always the App Store on iOS
		const TCHAR* HowToBuild = GetTargetStore() == EOneSdkStore::OneStore ? TEXT("Android 에서 PackageAndroid.bat OneStore 로 빌드하세요.")
			: GetTargetStore() == EOneSdkStore::GooglePlay ? TEXT("Android 에서 PackageAndroid.bat GooglePlay 로 빌드하세요.")
			: TEXT("iOS 로 빌드하세요.");
		AddText(Content, FString::Printf(TEXT("이 빌드에는 %s 결제가 없습니다. %s"), *StoreName(), HowToBuild), 22, NoticeColor);
	}

	// ── Common purchase (store-neutral) ──
	UVerticalBox* Common = AddSection(Content, TEXT("공통 결제 · OneSdk.purchase"),
		TEXT("스토어 중립 API. 원스토어 · 구글플레이 · 애플 화면이 같은 코드를 쓴다."), CommonAccent);

	UUniformGridPanel* Grid = AddButtonGrid(Common);
	Button_Connect = AddGridButton(Grid, TEXT("Service Connect"), [this]()
	{
		if (USamplePurchaseSubsystem* P = GetPurchases())
		{
			P->Connect();
		}
	});
	Button_QueryPurchases = AddGridButton(Grid, TEXT("구매 복원 (Query Purchases)"), [this]()
	{
		if (USamplePurchaseSubsystem* P = GetPurchases())
		{
			P->RestorePurchases();
		}
	});
	AddStoreButton(Grid, TEXT("구독 관리 화면"), [this]()
	{
		AddLog(TEXT("[ManageSubscription] launchManageSubscription (list)"));
		UOneSdkPurchase::LaunchManageSubscription(FOneSdkPurchaseData());
	});
	AddStoreButton(Grid, TEXT("마지막 구독 관리"), [this]()
	{
		const USamplePurchaseSubsystem* P = GetPurchases();
		if (!P || !P->GetLastSubscription().IsValid())
		{
			AddLog(TEXT("[ManageSubscription] No subscription yet - buy or restore purchases first."));
			return;
		}
		AddLog(FString::Printf(TEXT("[ManageSubscription] launchManageSubscription (%s)"), *P->GetLastSubscription().ProductId));
		UOneSdkPurchase::LaunchManageSubscription(P->GetLastSubscription());
	});
	AddStoreButton(Grid, TEXT("영수증 복사 (서버 검증용)"), [this]() { CopyReceipt(); });
	AddStoreButton(Grid, TEXT("상품 설명"), [this]() { LogProductDescriptions(); });
	Button_Disconnect = AddGridButton(Grid, TEXT("Disconnect"), [this]()
	{
		if (USamplePurchaseSubsystem* P = GetPurchases())
		{
			P->Disconnect();
		}
	});

	if (!SdkDebugLog.IsSet())
	{
		SdkDebugLog = GetDefault<UOneSdkSettings>()->bDebugLog;
	}
	UButton* DebugLogButton = AddStoreButton(Grid, TEXT("SDK 상세 로그: ") + OnOff(SdkDebugLog.GetValue()), nullptr);
	BindClick(DebugLogButton, [this, DebugLogButton]()
	{
		SdkDebugLog = !SdkDebugLog.GetValue();
		UOneSdkPurchase::SetDebugLog(SdkDebugLog.GetValue());
		SetButtonLabel(DebugLogButton, TEXT("SDK 상세 로그: ") + OnOff(SdkDebugLog.GetValue()));
		AddLog(FString::Printf(TEXT("[SDK] setDebugLog(%s)"), SdkDebugLog.GetValue() ? TEXT("true") : TEXT("false")));
	});

	AddText(Common, TEXT("관리형 상품"), 26, LabelColor);
	ScrollBox_INAPP = WidgetTree->ConstructWidget<UScrollBox>();
	ScrollBox_INAPP->SetOrientation(Orient_Horizontal);
	Common->AddChildToVerticalBox(ScrollBox_INAPP);

	AddText(Common, TEXT("구독형 상품"), 26, LabelColor);
	ScrollBox_SUBS = WidgetTree->ConstructWidget<UScrollBox>();
	ScrollBox_SUBS->SetOrientation(Orient_Horizontal);
	Common->AddChildToVerticalBox(ScrollBox_SUBS);

	// ── Purchase options ──
	if (Purchases)
	{
		UVerticalBox* OptionSection = AddSection(Content, TEXT("구매 옵션 · FOneSdkPurchaseParams"),
			TEXT("다음 구매에 얹는 값. 수량은 관리형 상품에, 구독 변경은 구독형 상품에 적용된다."), OptionAccent);
		UUniformGridPanel* Options = AddButtonGrid(OptionSection);

		UButton* QuantityButton = AddStoreButton(Options, FString::Printf(TEXT("수량: %d"), Purchases->Options.Quantity), nullptr);
		BindClick(QuantityButton, [this, QuantityButton]()
		{
			if (USamplePurchaseSubsystem* P = GetPurchases())
			{
				int32 Step = 0;
				for (int32 Index = 0; Index < UE_ARRAY_COUNT(QuantitySteps); ++Index)
				{
					if (QuantitySteps[Index] == P->Options.Quantity)
					{
						Step = (Index + 1) % UE_ARRAY_COUNT(QuantitySteps);
						break;
					}
				}
				P->Options.Quantity = QuantitySteps[Step];
				SetButtonLabel(QuantityButton, FString::Printf(TEXT("수량: %d"), P->Options.Quantity));
			}
		});

		// Subscription change - replaces another owned subscription (OldPurchase) with the one being bought
		AddToggleButton(Options, TEXT("구독 변경"), Purchases->Options.bReplaceSubscription);

		const UEnum* ModeEnum = StaticEnum<EOneSdkReplacementMode>();
		auto ModeLabel = [ModeEnum](EOneSdkReplacementMode Mode)
		{
			return TEXT("변경 방식: ") + ModeEnum->GetNameStringByValue(static_cast<int64>(Mode));
		};
		UButton* ModeButton = AddStoreButton(Options, ModeLabel(Purchases->Options.ReplacementMode), nullptr);
		BindClick(ModeButton, [this, ModeButton, ModeEnum, ModeLabel]()
		{
			if (USamplePurchaseSubsystem* P = GetPurchases())
			{
				// ChargeFullPrice is Google Play only - ONE store returns FeatureNotSupported for it
				const int32 Count = ModeEnum->NumEnums() - 1; // The last one is _MAX
				P->Options.ReplacementMode = static_cast<EOneSdkReplacementMode>((static_cast<int32>(P->Options.ReplacementMode) + 1) % Count);
				SetButtonLabel(ModeButton, ModeLabel(P->Options.ReplacementMode));
			}
		});

		BuildPurchaseOptionButtons(Options);
	}

	// ── Store extensions ──
	BuildExtensionSection(Content);
}

UButton* UStoreTestScreenBase::AddStoreButton(UUniformGridPanel* Grid, const FString& Label, TFunction<void()> OnClick)
{
	UButton* Button = AddGridButton(Grid, Label, MoveTemp(OnClick));
	Button->SetIsEnabled(IsStoreActive());
	return Button;
}

UButton* UStoreTestScreenBase::AddToggleButton(UUniformGridPanel* Grid, const FString& Label, bool& Value)
{
	bool* ValuePtr = &Value;
	UButton* Button = AddStoreButton(Grid, Label + TEXT(": ") + OnOff(Value), nullptr);
	BindClick(Button, [Button, Label, ValuePtr]()
	{
		*ValuePtr = !*ValuePtr;
		SetButtonLabel(Button, Label + TEXT(": ") + OnOff(*ValuePtr));
	});
	return Button;
}

USamplePurchaseSubsystem* UStoreTestScreenBase::GetPurchases() const
{
	return USamplePurchaseSubsystem::Get(this);
}

bool UStoreTestScreenBase::IsStoreActive() const
{
	const USamplePurchaseSubsystem* Purchases = GetPurchases();
	return IsStoreIncluded() && Purchases && Purchases->GetStore() == GetTargetStore();
}

FString UStoreTestScreenBase::StoreName() const
{
	switch (GetTargetStore())
	{
	case EOneSdkStore::OneStore:   return TEXT("원스토어");
	case EOneSdkStore::GooglePlay: return TEXT("구글플레이");
	case EOneSdkStore::AppStore:   return TEXT("애플 App Store");
	default:                       return TEXT("스토어");
	}
}

void UStoreTestScreenBase::AddResultLog(const FString& Tag, const FOneSdkPurchaseResult& Result)
{
	AddLog(Tag + TEXT(" ") + UOneSdkPurchase::DescribePurchaseResult(Result));
}

// ──────────────────────────────────────────────
// Product cells
// ──────────────────────────────────────────────

void UStoreTestScreenBase::RebuildProductCells()
{
	const USamplePurchaseSubsystem* Purchases = GetPurchases();
	if (!Purchases || !ScrollBox_INAPP || !ScrollBox_SUBS)
	{
		return;
	}
	ScrollBox_INAPP->ClearChildren();
	ScrollBox_SUBS->ClearChildren();
	if (!IsStoreActive())
	{
		return;
	}

	const TArray<FOneSdkProductDetails>& Products = Purchases->GetProducts();
	for (int32 Index = 0; Index < Products.Num(); ++Index)
	{
		const FOneSdkProductDetails& Product = Products[Index];
		(Product.Type == EOneSdkProductType::InApp ? ScrollBox_INAPP : ScrollBox_SUBS)->AddChild(MakeProductCell(Product, Index));
	}
}

UWidget* UStoreTestScreenBase::MakeProductCell(const FOneSdkProductDetails& Product, int32 Index)
{
	static const TCHAR* Thumbnails[] = { TEXT("Item0"), TEXT("Item1"), TEXT("Item2"), TEXT("Item3") };

	const USamplePurchaseSubsystem* Purchases = GetPurchases();
	const FSampleProductRow* Row = Purchases->FindRow(Product.ProductId);
	const FOneSdkPurchaseData* OwnedPurchase = Purchases->FindOwned(Product.ProductId);

	// Third line - the owned state first, otherwise the subscription terms (free trial, first payment price) or the reward
	FString Terms;
	if (OwnedPurchase)
	{
		Terms = Product.Type == EOneSdkProductType::InApp ? TEXT("보유 중")
			: OwnedPurchase->bIsAutoRenewing ? TEXT("구독 중") : TEXT("구독 중 (해지 예약)");
	}
	else if (Product.bHasSubscription && !Product.Subscription.FreeTrialPeriod.IsEmpty())
	{
		Terms = FString::Printf(TEXT("무료 체험 %s"), *FormatPeriod(Product.Subscription.FreeTrialPeriod));
	}
	else if (Product.bHasSubscription && (!Product.Subscription.IntroductoryPrice.IsEmpty() || Product.Subscription.IntroductoryPriceMicros > 0))
	{
		Terms = FString::Printf(TEXT("첫 결제 %s"), *FormatAmount(Product.Subscription.IntroductoryPrice,
			Product.Subscription.IntroductoryPriceMicros, Product.CurrencyCode));
	}
	else if (Row && Row->GoldReward > 0)
	{
		Terms = FString::Printf(TEXT("골드 +%s"), *FText::AsNumber(Row->GoldReward).ToString());
	}

	// White panel button - pressing it buys
	auto PanelBrush = [](const FLinearColor& Tint)
	{
		FSlateBrush Brush;
		Brush.SetResourceObject(Texture(TEXT("UI+Panel")));
		Brush.ImageSize = FVector2D(48.f, 48.f);
		Brush.DrawAs = ESlateBrushDrawType::Box;
		Brush.Margin = FMargin(0.25f);
		Brush.TintColor = FSlateColor(Tint);
		return Brush;
	};
	UButton* Button = WidgetTree->ConstructWidget<UButton>();
	// A drag that starts on a cell also scrolls the list (horizontal) and the screen (vertical) - same reason as USampleScreenBase::MakeButton
	Button->SetTouchMethod(EButtonTouchMethod::PreciseTap);
	Button->SetClickMethod(EButtonClickMethod::PreciseClick);
	FButtonStyle Style;
	Style.SetNormal(PanelBrush(FLinearColor::White));
	Style.SetHovered(PanelBrush(FLinearColor::White));
	Style.SetPressed(PanelBrush(FLinearColor(0.80f, 0.82f, 0.90f)));
	Style.SetDisabled(PanelBrush(FLinearColor(0.6f, 0.6f, 0.6f)));
	Style.SetNormalPadding(FMargin(10.f, 10.f, 10.f, 14.f));
	Style.SetPressedPadding(FMargin(10.f, 12.f, 10.f, 12.f));
	Button->SetStyle(Style);
	const FOneSdkProductDetails ProductCopy = Product;
	BindClick(Button, [this, ProductCopy]()
	{
		if (USamplePurchaseSubsystem* P = GetPurchases())
		{
			P->Purchase(ProductCopy);
		}
	});

	UOverlay* Layers = WidgetTree->ConstructWidget<UOverlay>();
	Button->SetContent(Layers);

	UVerticalBox* Stack = WidgetTree->ConstructWidget<UVerticalBox>();
	if (UOverlaySlot* StackSlot = Layers->AddChildToOverlay(Stack))
	{
		StackSlot->SetHorizontalAlignment(HAlign_Fill);
		StackSlot->SetVerticalAlignment(VAlign_Center);
	}

	UImage* Thumbnail = WidgetTree->ConstructWidget<UImage>();
	Thumbnail->SetBrushFromTexture(Texture(Thumbnails[Index % UE_ARRAY_COUNT(Thumbnails)]), false);
	USizeBox* ThumbnailSize = WidgetTree->ConstructWidget<USizeBox>();
	ThumbnailSize->SetWidthOverride(84.f);
	ThumbnailSize->SetHeightOverride(102.f);
	ThumbnailSize->SetContent(Thumbnail);
	if (UVerticalBoxSlot* ThumbnailSlot = Stack->AddChildToVerticalBox(ThumbnailSize))
	{
		ThumbnailSlot->SetHorizontalAlignment(HAlign_Center);
	}

	auto AddLine = [this, Stack](const FString& Text, int32 FontSize, const FLinearColor& Color, float TopPadding)
	{
		UTextBlock* Line = MakeText(Text, FontSize, Color);
		Line->SetJustification(ETextJustify::Center);
		Line->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
		if (UVerticalBoxSlot* LineSlot = Stack->AddChildToVerticalBox(Line))
		{
			LineSlot->SetHorizontalAlignment(HAlign_Fill);
			LineSlot->SetPadding(FMargin(0.f, TopPadding, 0.f, 0.f));
		}
	};
	AddLine(Product.Title.IsEmpty() ? Product.ProductId : Product.Title, 16, CellTitleColor, 6.f);
	AddLine(FormatPrice(Product), 15, CellPriceColor, 4.f);
	AddLine(Terms, 12, CellTermsColor, 4.f);

	if (OwnedPurchase)
	{
		UImage* Badge = WidgetTree->ConstructWidget<UImage>();
		Badge->SetBrushFromTexture(Texture(TEXT("Checked")), false);
		USizeBox* BadgeSize = WidgetTree->ConstructWidget<USizeBox>();
		BadgeSize->SetWidthOverride(40.f);
		BadgeSize->SetHeightOverride(40.f);
		BadgeSize->SetContent(Badge);
		if (UOverlaySlot* BadgeSlot = Layers->AddChildToOverlay(BadgeSize))
		{
			BadgeSlot->SetHorizontalAlignment(HAlign_Right);
			BadgeSlot->SetVerticalAlignment(VAlign_Top);
		}
	}

	USizeBox* CellSize = WidgetTree->ConstructWidget<USizeBox>();
	CellSize->SetWidthOverride(184.f);
	CellSize->SetHeightOverride(232.f);
	CellSize->SetContent(Button);
	return CellSize;
}

// ──────────────────────────────────────────────
// Status display
// ──────────────────────────────────────────────

void UStoreTestScreenBase::UpdateButtonStates()
{
	const USamplePurchaseSubsystem* Purchases = GetPurchases();
	const bool bActive = IsStoreActive();
	const bool bConnected = Purchases && Purchases->IsConnected();
	const bool bBusy = Purchases && Purchases->IsBusy();
	if (Button_Connect)
	{
		Button_Connect->SetIsEnabled(bActive && !bConnected && !bBusy);
	}
	if (Button_QueryPurchases)
	{
		Button_QueryPurchases->SetIsEnabled(bActive && bConnected && !bBusy);
	}
	if (Button_Disconnect)
	{
		Button_Disconnect->SetIsEnabled(bActive && bConnected);
	}
}

void UStoreTestScreenBase::UpdateGoldDisplay(int64 Gold)
{
	if (TextBlock_Gold)
	{
		TextBlock_Gold->SetText(FText::AsNumber(Gold));
	}
}

void UStoreTestScreenBase::OnNotice(const FSampleNotice& Notice)
{
	// Only the screen on top shows it - when the license screen is on top, this screen is covered
	if (GetTopScreen() == this)
	{
		ShowNotice(Notice.Title, Notice.Message, Notice.ErrorCode);
	}
}

void UStoreTestScreenBase::LogProductDescriptions()
{
	const USamplePurchaseSubsystem* Purchases = GetPurchases();
	if (!Purchases || Purchases->GetProducts().IsEmpty())
	{
		AddLog(TEXT("[Products] No products yet - connect first."));
		return;
	}
	// Google Play and the App Store return the localized description registered in the store console. ONE store has no description in its product details, so it is always an empty string
	for (const FOneSdkProductDetails& Product : Purchases->GetProducts())
	{
		AddLog(FString::Printf(TEXT("[Products] %s - description: \"%s\""), *Product.ProductId, *Product.Description));
	}
	if (GetTargetStore() == EOneSdkStore::OneStore)
	{
		AddLog(TEXT("[Products] ONE store has no product description - it is always empty."));
	}
}

void UStoreTestScreenBase::CopyReceipt()
{
	const USamplePurchaseSubsystem* Purchases = GetPurchases();
	const FOneSdkPurchaseData Purchase = Purchases ? Purchases->GetLastPurchase() : FOneSdkPurchaseData();
	if (!Purchase.IsValid())
	{
		AddLog(TEXT("[Receipt] No purchase yet - buy or restore purchases first."));
		return;
	}

	// The values sent for server verification - the server verifies OriginalJson with Signature, then grants
	// (ONE store: license key, Google Play: public key or the Google Play Developer API, App Store: App Store Server API)
	TSharedRef<FJsonObject> Receipt = MakeShared<FJsonObject>();
	Receipt->SetStringField(TEXT("store"), UEnum::GetValueAsString(GetTargetStore()));
	Receipt->SetStringField(TEXT("productId"), Purchase.ProductId);
	Receipt->SetStringField(TEXT("orderId"), Purchase.OrderId);
	Receipt->SetStringField(TEXT("purchaseToken"), Purchase.PurchaseToken);
	Receipt->SetStringField(TEXT("originalJson"), Purchase.OriginalJson);
	Receipt->SetStringField(TEXT("signature"), Purchase.Signature);

	FString Text;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Text);
	FJsonSerializer::Serialize(Receipt, Writer);
	FPlatformApplicationMisc::ClipboardCopy(*Text);

	AddLog(FString::Printf(TEXT("[Receipt] Copied %s (OrderId: %s) - originalJson %d chars, signature %d chars."),
		*Purchase.ProductId, *Purchase.OrderId, Purchase.OriginalJson.Len(), Purchase.Signature.Len()));
}

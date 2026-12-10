// Copyright One store Co., Ltd.

#include "OssProductCellBase.h"
#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Engine/Texture2D.h"

#define LOCTEXT_NAMESPACE "OssProductCell"

TSharedRef<SWidget> UOssProductCellBase::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}
	return Super::RebuildWidget();
}

void UOssProductCellBase::BuildDefaultLayout()
{
	UBorder* Root = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("RootBorder"));
	Root->SetBrushColor(FLinearColor(1.f, 1.f, 1.f, 0.08f));
	Root->SetPadding(FMargin(12.f, 8.f));
	WidgetTree->RootWidget = Root;

	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Row"));
	Root->SetContent(Row);

	auto MakeText = [this](const TCHAR* Name, int32 FontSize)
	{
		UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		FSlateFontInfo Font = Text->GetFont();
		Font.Size = FontSize;
		Text->SetFont(Font);
		Text->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		return Text;
	};

	TextBlock_Title = MakeText(TEXT("TextBlock_Title"), 18);
	if (UHorizontalBoxSlot* BoxSlot = Row->AddChildToHorizontalBox(TextBlock_Title))
	{
		BoxSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		BoxSlot->SetVerticalAlignment(VAlign_Center);
	}

	TextBlock_Price = MakeText(TEXT("TextBlock_Price"), 18);
	if (UHorizontalBoxSlot* BoxSlot = Row->AddChildToHorizontalBox(TextBlock_Price))
	{
		BoxSlot->SetPadding(FMargin(12.f, 0.f));
		BoxSlot->SetVerticalAlignment(VAlign_Center);
	}

	UTextBlock* OwnedLabel = MakeText(TEXT("Badge_Owned"), 16);
	OwnedLabel->SetText(LOCTEXT("Owned", "구독 중"));
	OwnedLabel->SetVisibility(ESlateVisibility::Collapsed);
	Badge_Owned = OwnedLabel;
	if (UHorizontalBoxSlot* BoxSlot = Row->AddChildToHorizontalBox(OwnedLabel))
	{
		BoxSlot->SetPadding(FMargin(0.f, 0.f, 12.f, 0.f));
		BoxSlot->SetVerticalAlignment(VAlign_Center);
	}

	Button_Buy = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("Button_Buy"));
	UTextBlock* BuyLabel = MakeText(TEXT("BuyLabel"), 16);
	BuyLabel->SetText(LOCTEXT("Buy", "구매"));
	BuyLabel->SetColorAndOpacity(FSlateColor(FLinearColor::Black));
	Button_Buy->AddChild(BuyLabel);
	if (UHorizontalBoxSlot* BoxSlot = Row->AddChildToHorizontalBox(Button_Buy))
	{
		BoxSlot->SetVerticalAlignment(VAlign_Center);
	}
}

void UOssProductCellBase::InitializeCell(const FOnlineStoreOfferRef& InOffer)
{
	OfferId = InOffer->OfferId;
	Title = InOffer->Title;
	const FString* Type = InOffer->DynamicFields.Find(TEXT("ProductType"));
	ProductType = Type ? *Type : TEXT("unknown");
	Price = FormatPrice(*InOffer, ProductType == TEXT("subscription") || ProductType == TEXT("auto"));
	bInitialized = true;

	ApplyTexts();
	OnCellInitialized();
}

void UOssProductCellBase::ApplyTexts()
{
	if (TextBlock_Title)
	{
		// A layout with no TextBlock_Price gets the price as the title's second line
		const bool bPriceInTitle = !TextBlock_Price && !Price.IsEmpty();
		TextBlock_Title->SetText(bPriceInTitle ? FText::Format(INVTEXT("{0}\n{1}"), Title, Price) : Title);
	}
	if (TextBlock_Price)
	{
		TextBlock_Price->SetText(Price);
	}
}

FText UOssProductCellBase::FormatPrice(const FOnlineStoreOffer& Offer, bool bSubscription)
{
	FString Price = Offer.PriceText.ToString();
	const FString* MicrosField = Offer.DynamicFields.Find(TEXT("PriceAmountMicros"));
	const int64 Micros = MicrosField ? FCString::Atoi64(**MicrosField) : 0;
	if ((Price.IsEmpty() || Price.IsNumeric()) && Micros > 0)
	{
		Price = FText::AsNumber(Micros / 1000000).ToString();
		if (Offer.CurrencyCode == TEXT("KRW"))
		{
			Price += TEXT("원"); // the cell font may not have the won sign
		}
		else if (!Offer.CurrencyCode.IsEmpty())
		{
			Price = Offer.CurrencyCode + TEXT(" ") + Price;
		}
	}
	else if (Price.IsEmpty())
	{
		Price = Offer.GetDisplayPrice().ToString();
	}
	if (Price.IsEmpty() || !bSubscription)
	{
		return FText::FromString(Price);
	}

	// Billing period from the ProductDetail JSON: ONE store sends subscriptionPeriodUnitCode as a word (DAY / WEEK / MONTH / YEAR)
	// with the count in subscriptionPeriod; ISO 8601 codes (P1M) are accepted too. Common ones in Korean, others as-is.
	FString Period;
	FString Count;
	if (const FString* Json = Offer.DynamicFields.Find(TEXT("OriginalJson")))
	{
		TSharedPtr<FJsonObject> Object;
		if (FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(*Json), Object) && Object.IsValid())
		{
			Object->TryGetStringField(TEXT("subscriptionPeriodUnitCode"), Period);
			Object->TryGetStringField(TEXT("subscriptionPeriod"), Count);
		}
	}
	if (Period.Len() >= 3 && Period[0] == TEXT('P'))
	{
		Count = Period.Mid(1, Period.Len() - 2);
		const TCHAR Letter = Period[Period.Len() - 1];
		Period = Letter == TEXT('D') ? TEXT("DAY") : Letter == TEXT('W') ? TEXT("WEEK") : Letter == TEXT('M') ? TEXT("MONTH") : Letter == TEXT('Y') ? TEXT("YEAR") : Period;
	}
	FString Unit;
	if      (Period == TEXT("DAY"))   Unit = TEXT("일");
	else if (Period == TEXT("WEEK"))  Unit = TEXT("주");
	else if (Period == TEXT("MONTH")) Unit = TEXT("월");
	else if (Period == TEXT("YEAR"))  Unit = TEXT("년");
	else                              Unit = Period;
	if (!Unit.IsEmpty() && !Count.IsEmpty() && Count != TEXT("1"))
	{
		Unit = Count + (Period == TEXT("MONTH") ? TEXT("개월") : Unit); // "3개월", "2주"
	}
	return FText::FromString(Unit.IsEmpty() ? Price : FString::Printf(TEXT("%s / %s"), *Price, *Unit));
}

void UOssProductCellBase::SetThumbnailTexture(UTexture2D* Texture)
{
	if (Image_Thumbnail && Texture)
	{
		Image_Thumbnail->SetBrushFromTexture(Texture, false);
	}
}

void UOssProductCellBase::SetOwned(bool bInOwned)
{
	bOwned = bInOwned;
	ApplyOwned();
}

void UOssProductCellBase::ApplyOwned()
{
	if (Badge_Owned)
	{
		// Never hit-testable: the cell button under it keeps receiving the click
		Badge_Owned->SetVisibility(bOwned ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void UOssProductCellBase::NativeConstruct()
{
	Super::NativeConstruct();
	for (UButton* Button : { Button_Buy.Get(), Button_Item.Get() })
	{
		if (Button && !Button->OnClicked.IsAlreadyBound(this, &UOssProductCellBase::HandleBuyClicked))
		{
			Button->OnClicked.AddDynamic(this, &UOssProductCellBase::HandleBuyClicked);
		}
	}
	if (bInitialized)
	{
		ApplyTexts();
	}
	ApplyOwned();
}

void UOssProductCellBase::HandleBuyClicked()
{
	OnCellClicked.ExecuteIfBound(OfferId);
}

#undef LOCTEXT_NAMESPACE

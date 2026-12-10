// Copyright One store Co., Ltd.

#include "GooglePlayTestScreen.h"
#include "PlayStoreExtensions.h"
#include "SamplePurchaseSubsystem.h"

FLinearColor UGooglePlayTestScreen::GetAccentColor() const
{
	return FLinearColor(0.20f, 0.66f, 0.33f); // Google Play green
}

void UGooglePlayTestScreen::BuildPurchaseOptionButtons(UUniformGridPanel* Grid)
{
	// FGooglePlayPurchaseOptions - the account identifiers are always sent; the base plan, offer and purchase option IDs are the ones written in the product table (DT_Products)
	AddToggleButton(Grid, TEXT("개인 맞춤 가격 고지"), GetPurchases()->Options.bOfferPersonalized);
}

void UGooglePlayTestScreen::BuildExtensionSection(UVerticalBox* Content)
{
	UVerticalBox* Section = AddSection(Content, TEXT("구글플레이 익스텐션 · UPlayStoreExtensions"),
		TEXT("Google Play 에만 있는 기능. storeExtensions(GooglePlayExtensions.class). 구글플레이 어댑터가 아니면 꺼진다."),
		GetAccentColor());
	UUniformGridPanel* Grid = AddButtonGrid(Section);

	AddStoreButton(Grid, TEXT("마지막 구매 계정 ID"), [this]()
	{
		const USamplePurchaseSubsystem* Purchases = GetPurchases();
		const FOneSdkPurchaseData Purchase = Purchases ? Purchases->GetLastPurchase() : FOneSdkPurchaseData();
		if (!Purchase.IsValid())
		{
			AddLog(TEXT("[Google Play] No purchase yet - buy or restore purchases first."));
			return;
		}
		AddLog(FString::Printf(TEXT("[Google Play] %s accountId: \"%s\", profileId: \"%s\""), *Purchase.ProductId,
			*UPlayStoreExtensions::AccountId(Purchase), *UPlayStoreExtensions::ProfileId(Purchase)));
	});
}

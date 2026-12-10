// Copyright One store Co., Ltd.

#include "AppStoreTestScreen.h"
#include "AppStoreExtensions.h"
#include "SamplePurchaseSubsystem.h"
#include "Misc/DateTime.h"

FLinearColor UAppStoreTestScreen::GetAccentColor() const
{
	return FLinearColor(0.04f, 0.52f, 1.f); // App Store blue
}

void UAppStoreTestScreen::BuildPurchaseOptionButtons(UUniformGridPanel* Grid)
{
	// FAppStorePurchaseOptions - the account token (UUID) is always sent.
	// Ask to Buy: in Family Sharing, a guardian approves a child's purchase. When on, the purchase comes back Pending in the sandbox
	AddToggleButton(Grid, TEXT("자녀 구입 요청 테스트 (샌드박스)"), GetPurchases()->Options.bSimulateAskToBuy);
}

void UAppStoreTestScreen::BuildExtensionSection(UVerticalBox* Content)
{
	UVerticalBox* Section = AddSection(Content, TEXT("App Store 익스텐션 · UAppStoreExtensions"),
		TEXT("App Store 에만 있는 기능. storeExtensions(AppStoreExtensions.self). iOS 빌드가 아니면 꺼진다."),
		GetAccentColor());
	UUniformGridPanel* Grid = AddButtonGrid(Section);

	AddStoreButton(Grid, TEXT("구매 복원 (AppStore.sync)"), [this]() { RestoreFromAppStore(); });

	AddStoreButton(Grid, TEXT("환불 요청 (마지막 구매)"), [this]() { RequestRefund(); });

	AddStoreButton(Grid, TEXT("마지막 구매 계정 토큰"), [this]()
	{
		const USamplePurchaseSubsystem* Purchases = GetPurchases();
		const FOneSdkPurchaseData Purchase = Purchases ? Purchases->GetLastPurchase() : FOneSdkPurchaseData();
		if (!Purchase.IsValid())
		{
			AddLog(TEXT("[App Store] No purchase yet - buy or restore purchases first."));
			return;
		}
		AddLog(FString::Printf(TEXT("[App Store] %s appAccountToken: \"%s\""), *Purchase.ProductId, *UAppStoreExtensions::AppAccountToken(Purchase)));
	});

	AddStoreButton(Grid, TEXT("결제 가능 여부"), [this]()
	{
		// false on a device where purchases are blocked by Screen Time or device management - use it to hide the shop button. It can change while the app runs, so read it each time
		AddLog(FString::Printf(TEXT("[App Store] canMakePayments: %s"), UAppStoreExtensions::CanMakePayments() ? TEXT("true") : TEXT("false")));
	});

	AddStoreButton(Grid, TEXT("스토어프론트 (국가)"), [this]()
	{
		AddLog(TEXT("[App Store] storefront..."));
		UAppStoreExtensions::QueryStorefront(FAppStoreStorefrontCallback::CreateWeakLambda(this, [this](const FAppStoreStorefront& Storefront)
		{
			AddLog(Storefront.IsValid()
				? FString::Printf(TEXT("[App Store] storefront: country %s, id %s"), *Storefront.CountryCode, *Storefront.StorefrontId)
				: FString(TEXT("[App Store] storefront: unknown")));
		}));
	});

	AddStoreButton(Grid, TEXT("오퍼 코드 입력"), [this]()
	{
		// Only shows the sheet (iOS 16 or later) - a purchase made with the code arrives through OnPurchasesUpdated
		AddLog(TEXT("[App Store] presentOfferCodeRedeemSheet..."));
		UAppStoreExtensions::PresentOfferCodeRedeemSheet(FOneSdkPurchaseCallback::CreateWeakLambda(this, [this](const FOneSdkPurchaseResult& Result)
		{
			AddResultLog(TEXT("[App Store]"), Result);
		}));
	});

	AddStoreButton(Grid, TEXT("가족 공유 여부"), [this]() { LogFamilyShareable(); });

	AddStoreButton(Grid, TEXT("홍보 구매 지원 여부"), [this]()
	{
		// true on iOS 16.4 or later - the sample purchase manager receives a promoted purchase and goes straight to the purchase (USamplePurchaseSubsystem)
		AddLog(FString::Printf(TEXT("[App Store] isPromotedPurchaseSupported: %s"),
			UAppStoreExtensions::IsPromotedPurchaseSupported() ? TEXT("true") : TEXT("false")));
	});

	AddStoreButton(Grid, TEXT("구독 만료 · 갱신 시각"), [this]()
	{
		const USamplePurchaseSubsystem* Purchases = GetPurchases();
		const FOneSdkPurchaseData Subscription = Purchases ? Purchases->GetLastSubscription() : FOneSdkPurchaseData();
		if (!Subscription.IsValid())
		{
			AddLog(TEXT("[App Store] No subscription yet - buy or restore purchases first."));
			return;
		}
		const int64 ExpirationMs = UAppStoreExtensions::ExpirationTime(Subscription);
		AddLog(ExpirationMs > 0
			? FString::Printf(TEXT("[App Store] %s expires or renews at %s (UTC)"), *Subscription.ProductId,
				*FDateTime::FromUnixTimestamp(ExpirationMs / 1000).ToString(TEXT("%Y-%m-%d %H:%M:%S")))
			: FString::Printf(TEXT("[App Store] %s has no expiration date."), *Subscription.ProductId));
	});
}

void UAppStoreTestScreen::RestoreFromAppStore()
{
	// The App Store sign-in sheet may appear - call it only when the user pressed the button
	AddLog(TEXT("[App Store] restorePurchases (AppStore.sync)..."));
	UAppStoreExtensions::RestorePurchases(FOneSdkPurchaseCallback::CreateWeakLambda(this, [this](const FOneSdkPurchaseResult& Result)
	{
		AddResultLog(TEXT("[App Store]"), Result);
		if (Result.IsOk())
		{
			if (USamplePurchaseSubsystem* Purchases = GetPurchases())
			{
				Purchases->RestorePurchases();
			}
		}
	}));
}

void UAppStoreTestScreen::LogFamilyShareable()
{
	const USamplePurchaseSubsystem* Purchases = GetPurchases();
	if (!Purchases || Purchases->GetProducts().IsEmpty())
	{
		AddLog(TEXT("[App Store] No products yet - connect first."));
		return;
	}
	// Family Sharing is read from the product details the store returned (for the product description, see the 상품 설명 (product description) button of the common purchase section)
	for (const FOneSdkProductDetails& Product : Purchases->GetProducts())
	{
		AddLog(FString::Printf(TEXT("[App Store] %s - familyShareable: %s"), *Product.ProductId,
			UAppStoreExtensions::IsFamilyShareable(Product) ? TEXT("true") : TEXT("false")));
	}
}

void UAppStoreTestScreen::RequestRefund()
{
	const USamplePurchaseSubsystem* Purchases = GetPurchases();
	const FOneSdkPurchaseData Purchase = Purchases ? Purchases->GetLastPurchase() : FOneSdkPurchaseData();
	if (!Purchase.IsValid())
	{
		AddLog(TEXT("[App Store] No purchase yet - buy or restore purchases first."));
		return;
	}

	// Only shows the sheet - if the refund goes through, Refunded arrives later through OnPurchasesUpdated
	AddLog(FString::Printf(TEXT("[App Store] beginRefundRequest (%s)..."), *Purchase.ProductId));
	UAppStoreExtensions::BeginRefundRequest(Purchase, FOneSdkPurchaseCallback::CreateWeakLambda(this, [this](const FOneSdkPurchaseResult& Result)
	{
		AddResultLog(TEXT("[App Store]"), Result);
	}));
}

// Copyright One store Co., Ltd.

#include "OneStoreTestScreen.h"
#include "LicenseTestScreen.h"
#include "SamplePurchaseSubsystem.h"

FLinearColor UOneStoreTestScreen::GetAccentColor() const
{
	return FLinearColor(1.f, 0.25f, 0.33f); // ONE store red
}

void UOneStoreTestScreen::BuildPurchaseOptionButtons(UUniformGridPanel* Grid)
{
	USamplePurchaseSubsystem* Purchases = GetPurchases();
	// FOneStorePurchaseOptions - the product name shown on the payment screen, promotion (with the game user ID). DeveloperPayload is always sent
	AddToggleButton(Grid, TEXT("상품명 지정"), Purchases->Options.bOverrideProductName);
	AddToggleButton(Grid, TEXT("프로모션 적용"), Purchases->Options.bApplyPromotion);
}

void UOneStoreTestScreen::BuildExtensionSection(UVerticalBox* Content)
{
	UVerticalBox* Section = AddSection(Content, TEXT("원스토어 익스텐션 · UOneStoreExtensions"),
		TEXT("원스토어에만 있는 기능. storeExtensions(OneStoreExtensions.class). 원스토어 어댑터가 아니면 꺼진다."),
		GetAccentColor());
	UUniformGridPanel* Grid = AddButtonGrid(Section);

	AddStoreButton(Grid, TEXT("앱 라이선스 (ALC)"), [this]() { OpenScreen(ULicenseTestScreen::StaticClass()); });

	AddStoreButton(Grid, TEXT("원스토어 로그인"), [this]()
	{
		AddLog(TEXT("[ONE store] launchSignInFlow..."));
		UOneStoreExtensions::LaunchSignInFlow(FOneStoreCallback::CreateWeakLambda(this, [this](const FOneStoreResult& Result)
		{
			LogOneStoreResult(TEXT("[ONE store]"), Result);
		}));
	});

	AddStoreButton(Grid, TEXT("업데이트 · 설치"), [this]()
	{
		AddLog(TEXT("[ONE store] launchUpdateOrInstallFlow..."));
		UOneStoreExtensions::LaunchUpdateOrInstallFlow(FOneStoreCallback::CreateWeakLambda(this, [this](const FOneStoreResult& Result)
		{
			LogOneStoreResult(TEXT("[ONE store]"), Result);
		}));
	});

	AddStoreButton(Grid, TEXT("스토어 코드 (S2S)"), [this]()
	{
		AddLog(TEXT("[ONE store] fetchStoreCode..."));
		UOneStoreExtensions::FetchStoreCode(FOneStoreStoreCodeCallback::CreateWeakLambda(this,
			[this](const FOneSdkPurchaseResult& Result, const FString& StoreCode)
		{
			if (Result.IsOk())
			{
				AddLog(FString::Printf(TEXT("[ONE store] storeCode: %s"), *StoreCode));
			}
			else
			{
				AddResultLog(TEXT("[ONE store]"), Result);
			}
		}));
	});

	AddStoreButton(Grid, TEXT("설치 스토어"), [this]()
	{
		AddLog(FString::Printf(TEXT("[ONE store] storeType: %s"), *UEnum::GetValueAsString(UOneStoreExtensions::GetStoreType())));
	});

	AddStoreButton(Grid, TEXT("마지막 구매 Payload"), [this]()
	{
		const USamplePurchaseSubsystem* Purchases = GetPurchases();
		const FOneSdkPurchaseData Purchase = Purchases ? Purchases->GetLastPurchase() : FOneSdkPurchaseData();
		if (!Purchase.IsValid())
		{
			AddLog(TEXT("[ONE store] No purchase yet - buy or restore purchases first."));
			return;
		}
		AddLog(FString::Printf(TEXT("[ONE store] %s developerPayload: \"%s\""), *Purchase.ProductId, *UOneStoreExtensions::DeveloperPayload(Purchase)));
	});

	// Legacy monthly plan (AUTO) - new products use SUBS. Only meaningful when AUTO products are already registered
	AddStoreButton(Grid, TEXT("월정액 해지 예약 (AUTO)"), [this]() { ManageRecurring(EOneStoreRecurringAction::Cancel); });
	AddStoreButton(Grid, TEXT("월정액 해지 취소 (AUTO)"), [this]() { ManageRecurring(EOneStoreRecurringAction::Reactivate); });
}

void UOneStoreTestScreen::ManageRecurring(EOneStoreRecurringAction Action)
{
	AddLog(TEXT("[ONE store] Querying AUTO purchases..."));
	UOneSdkPurchase::QueryPurchases(EOneSdkProductType::Auto, FOneSdkPurchasesCallback::CreateWeakLambda(this,
		[this, Action](const FOneSdkPurchasesResult& Result)
	{
		if (!Result.IsOk())
		{
			AddLog(FString::Printf(TEXT("[ONE store] AUTO query failed - %s (%s) %s"),
				*UEnum::GetValueAsString(Result.Status), *Result.ErrorCode, *Result.Message));
			return;
		}
		if (Result.Purchases.IsEmpty())
		{
			AddLog(TEXT("[ONE store] No AUTO (legacy monthly) purchase - nothing to manage."));
			return;
		}

		const FOneSdkPurchaseData& Purchase = Result.Purchases[0];
		AddLog(FString::Printf(TEXT("[ONE store] manageRecurringProduct(%s, %s)..."), *Purchase.ProductId, *UEnum::GetValueAsString(Action)));
		UOneStoreExtensions::ManageRecurringProduct(Purchase, Action, FOneSdkPurchaseCallback::CreateWeakLambda(this,
			[this](const FOneSdkPurchaseResult& Managed)
		{
			AddResultLog(TEXT("[ONE store]"), Managed);
		}));
	}));
}

void UOneStoreTestScreen::LogOneStoreResult(const FString& Tag, const FOneStoreResult& Result)
{
	if (Result.IsOk())
	{
		AddLog(FString::Printf(TEXT("%s %s OK"), *Tag, *Result.Operation));
	}
	else
	{
		AddLog(FString::Printf(TEXT("%s %s failed - %s (%s) %s"), *Tag, *Result.Operation,
			*UEnum::GetValueAsString(Result.Status), *Result.ErrorCode, *Result.Message));
	}
}

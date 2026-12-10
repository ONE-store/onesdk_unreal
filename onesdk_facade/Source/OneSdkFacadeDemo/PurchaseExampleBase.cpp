// Copyright One store Co., Ltd.

#include "PurchaseExampleBase.h"
#include "OneSdkPurchase.h"
#include "SamplePurchaseSubsystem.h"

void UPurchaseExampleBase::ExampleLog(const FString& Message)
{
	if (USamplePurchaseSubsystem* Purchases = USamplePurchaseSubsystem::Get(this))
	{
		Purchases->Log(TEXT("[Blueprint] ") + Message);
	}
}

void UPurchaseExampleBase::LogPurchaseResult(const FOneSdkPurchaseResult& Result)
{
	ExampleLog(UOneSdkPurchase::DescribePurchaseResult(Result));
}

void UPurchaseExampleBase::ShowProducts(const FOneSdkProductDetailsResult& Result)
{
	if (!Result.IsOk())
	{
		ExampleLog(FString::Printf(TEXT("Query Product Details failed - %s (%s) %s"),
			*UEnum::GetValueAsString(Result.Status), *Result.ErrorCode, *Result.Message));
		return;
	}
	ExampleLog(FString::Printf(TEXT("Query Product Details OK - %d product(s)"), Result.ProductDetails.Num()));
	for (const FOneSdkProductDetails& Product : Result.ProductDetails)
	{
		// The product description is the localized text registered in the store - the App Store and Google Play return it (ONE store always returns an empty string)
		ExampleLog(FString::Printf(TEXT("  - %s \"%s\" %s%s"), *Product.ProductId, *Product.Title, *Product.FormattedPrice,
			Product.Description.IsEmpty() ? TEXT("") : *(TEXT(" - ") + Product.Description)));
	}
	OnProducts.Broadcast(Result.ProductDetails);
}

void UPurchaseExampleBase::LogPurchases(const FOneSdkPurchasesResult& Result)
{
	if (!Result.IsOk())
	{
		ExampleLog(FString::Printf(TEXT("Query Purchases failed - %s (%s) %s"),
			*UEnum::GetValueAsString(Result.Status), *Result.ErrorCode, *Result.Message));
		return;
	}
	ExampleLog(FString::Printf(TEXT("Query Purchases OK - %d purchase(s)"), Result.Purchases.Num()));
	for (const FOneSdkPurchaseData& Purchase : Result.Purchases)
	{
		ExampleLog(FString::Printf(TEXT("  - %s %s confirmed=%d"), *Purchase.ProductId,
			*UEnum::GetValueAsString(Purchase.State), Purchase.bIsConfirmed ? 1 : 0));
	}
}

bool UPurchaseExampleBase::NeedsConfirm(const FOneSdkPurchaseData& Purchase) const
{
	// Pending (waiting for approval) is not granted - when it completes, Purchased arrives through OnPurchasesUpdated
	return Purchase.IsValid() && Purchase.State == EOneSdkPurchaseState::Purchased && !Purchase.bIsConfirmed;
}

void UPurchaseExampleBase::GrantReward(const FOneSdkPurchaseData& Purchase)
{
	if (USamplePurchaseSubsystem* Purchases = USamplePurchaseSubsystem::Get(this))
	{
		Purchases->GrantOnce(Purchase);
	}
}

bool UPurchaseExampleBase::IsConsumable(const FOneSdkPurchaseData& Purchase) const
{
	const USamplePurchaseSubsystem* Purchases = USamplePurchaseSubsystem::Get(this);
	return Purchases && Purchases->IsConsumable(Purchase);
}

UWorld* UPurchaseExampleBase::GetWorld() const
{
	// The Blueprint demo screen is the Outer - a class default object (CDO) has no world
	const UObject* Outer = HasAnyFlags(RF_ClassDefaultObject) ? nullptr : GetOuter();
	return Outer ? Outer->GetWorld() : nullptr;
}

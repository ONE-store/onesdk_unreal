// Copyright One store Co., Ltd.

#include "OneSdkPurchaseSubsystem.h"
#include "OneSdkPurchase.h"

void UOneSdkPurchaseSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Handle = UOneSdkPurchase::OnPurchasesUpdated().AddUObject(this, &UOneSdkPurchaseSubsystem::Relay);
}

void UOneSdkPurchaseSubsystem::Deinitialize()
{
	UOneSdkPurchase::OnPurchasesUpdated().Remove(Handle);
	Super::Deinitialize();
}

void UOneSdkPurchaseSubsystem::Relay(const FOneSdkPurchasesResult& Result)
{
	OnPurchasesUpdated.Broadcast(Result);
}

// Copyright One store Co., Ltd.

#include "OnlineExternalUIONEstore.h"
#include "OnlineSubsystemONEstore.h"
#include "OnlineIdentityONEstore.h"
#include "OnlinePurchaseONEstore.h"
#include "OnlineError.h"
#include "HAL/PlatformProcess.h"

FOnlineExternalUIONEstore::FOnlineExternalUIONEstore(FOnlineSubsystemONEstore* InSubsystem)
	: Subsystem(InSubsystem)
{
	check(Subsystem != nullptr);
}

bool FOnlineExternalUIONEstore::ShowLoginUI(const int ControllerIndex, bool bShowOnlineOnly, bool bShowSkipButton, const FOnLoginUIClosedDelegate& Delegate)
{
	IOnlineIdentityPtr OnlineIdentity = Subsystem->GetIdentityInterface();
	if (!OnlineIdentity.IsValid())
	{
		return false;
	}

	if (OnlineIdentity->GetLoginStatus(ControllerIndex) == ELoginStatus::LoggedIn)
	{
		FUniqueNetIdPtr UniqueNetId = OnlineIdentity->GetUniquePlayerId(ControllerIndex);
		Subsystem->ExecuteNextTick([Delegate, UniqueNetId, ControllerIndex]()
		{
			Delegate.ExecuteIfBound(UniqueNetId, ControllerIndex, FOnlineError::Success());
		});
		return true;
	}

	TSharedPtr<FDelegateHandle> DelegateHandle = MakeShared<FDelegateHandle>();
	*DelegateHandle = OnlineIdentity->AddOnLoginCompleteDelegate_Handle(ControllerIndex, FOnLoginCompleteDelegate::CreateLambda(
		[this, DelegateHandle, Delegate](int32 LocalUserNum, bool bWasSuccessful, const FUniqueNetId& UserId, const FString& ErrorString)
		{
			FOnlineError Error(bWasSuccessful);
			if (!bWasSuccessful)
			{
				Error.SetFromErrorCode(ErrorString);
			}
			Delegate.ExecuteIfBound(UserId.IsValid() ? UserId.AsShared() : FUniqueNetIdPtr(), LocalUserNum, Error);

			if (IOnlineIdentityPtr Identity = Subsystem->GetIdentityInterface())
			{
				Identity->ClearOnLoginCompleteDelegate_Handle(LocalUserNum, *DelegateHandle);
			}
		}));
	OnlineIdentity->Login(ControllerIndex, FOnlineAccountCredentials());
	return true;
}

bool FOnlineExternalUIONEstore::ShowWebURL(const FString& Url, const FShowWebUrlParams& ShowParams, const FOnShowWebUrlClosedDelegate& Delegate)
{
	FPlatformProcess::LaunchURL(*Url, nullptr, nullptr);
	return true;
}

bool FOnlineExternalUIONEstore::ShowStoreUI(int32 LocalUserNum, const FShowStoreParams& ShowParams, const FOnShowStoreUIClosedDelegate& Delegate)
{
	// ONE store has no product page API; the closest thing is the subscription management screen.
	FString PurchaseToken;
	if (!ShowParams.ProductId.IsEmpty())
	{
		if (FOnlinePurchaseONEstorePtr Purchase = Subsystem->GetPurchaseONEstore())
		{
			PurchaseToken = Purchase->FindSubscriptionToken(ShowParams.ProductId);
		}
		if (PurchaseToken.IsEmpty())
		{
			UE_LOG_ONLINE(Log, TEXT("FOnlineExternalUIONEstore::ShowStoreUI: no known subscription for %s, opening the subscription list"), *ShowParams.ProductId);
		}
	}

	// The SDK gives no close callback; the delegate fires when the app is reactivated.
	Subsystem->SetPendingStoreUIClosedDelegate(Delegate);
	return Subsystem->LaunchManageSubscription(PurchaseToken);
}

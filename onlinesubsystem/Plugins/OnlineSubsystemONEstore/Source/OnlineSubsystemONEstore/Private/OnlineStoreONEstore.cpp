// Copyright One store Co., Ltd.

#include "OnlineStoreONEstore.h"
#include "OnlineSubsystemONEstore.h"
#include "OnlineSubsystemONEstoreTypes.h"
#include "ONEstoreConnection.h"
#include "ONEstoreJavaBridge.h"
#include "ONEstoreRuntimeSettings.h"

FOnlineStoreONEstoreV2::FOnlineStoreONEstoreV2(FOnlineSubsystemONEstore* InSubsystem)
	: Subsystem(InSubsystem)
{
	check(Subsystem != nullptr);
}

// -------------------------------------------------------------------- IOnlineStoreV2

void FOnlineStoreONEstoreV2::QueryCategories(const FUniqueNetId& UserId, const FOnQueryOnlineStoreCategoriesComplete& Delegate)
{
	Subsystem->ExecuteNextTick([Delegate]()
	{
		Delegate.ExecuteIfBound(false, TEXT("ONE store has no catalog categories"));
	});
}

void FOnlineStoreONEstoreV2::GetCategories(TArray<FOnlineStoreCategory>& OutCategories) const
{
	OutCategories.Empty();
}

void FOnlineStoreONEstoreV2::QueryOffersByFilter(const FUniqueNetId& UserId, const FOnlineStoreFilter& Filter, const FOnQueryOnlineStoreOffersComplete& Delegate)
{
	Subsystem->ExecuteNextTick([Delegate]()
	{
		Delegate.ExecuteIfBound(false, TArray<FUniqueOfferId>(), TEXT("QueryOffersByFilter is not supported by ONE store; use QueryOffersById"));
	});
}

void FOnlineStoreONEstoreV2::QueryOffersById(const FUniqueNetId& UserId, const TArray<FUniqueOfferId>& OfferIds, const FOnQueryOnlineStoreOffersComplete& Delegate)
{
	if (OfferIds.IsEmpty())
	{
		Subsystem->ExecuteNextTick([Delegate, OfferIds]()
		{
			Delegate.ExecuteIfBound(false, OfferIds, TEXT("No offers to query for"));
		});
		return;
	}

	if (InFlight.IsSet())
	{
		FQuery& Target = Pending.IsSet() ? Pending.GetValue() : Pending.Emplace();
		for (const FUniqueOfferId& OfferId : OfferIds)
		{
			Target.OfferIds.AddUnique(OfferId);
		}
		Target.Delegates.Add(Delegate);
		UE_LOG_ONLINE_STOREV2(Log, TEXT("FOnlineStoreONEstoreV2::QueryOffersById coalesced %d offers into the pending query"), OfferIds.Num());
		return;
	}

	FQuery& Query = InFlight.Emplace();
	Query.OfferIds = OfferIds;
	Query.Delegates.Add(Delegate);
	StartQuery();
}

void FOnlineStoreONEstoreV2::GetOffers(TArray<FOnlineStoreOfferRef>& OutOffers) const
{
	for (const TPair<FUniqueOfferId, TSharedRef<FOnlineStoreOffer>>& Pair : CachedOffers)
	{
		OutOffers.Add(Pair.Value);
	}
}

TSharedPtr<FOnlineStoreOffer> FOnlineStoreONEstoreV2::GetOffer(const FUniqueOfferId& OfferId) const
{
	const TSharedRef<FOnlineStoreOffer>* Existing = CachedOffers.Find(OfferId);
	return Existing ? TSharedPtr<FOnlineStoreOffer>(*Existing) : nullptr;
}

// -------------------------------------------------------------------- internals

void FOnlineStoreONEstoreV2::StartQuery()
{
	const int32 RequestId = Subsystem->AllocateRequestId();
	InFlight->RequestId = RequestId;

	UE_LOG_ONLINE_STOREV2(Log, TEXT("FOnlineStoreONEstoreV2: querying %d offers (request %d)"), InFlight->OfferIds.Num(), RequestId);

	Subsystem->GetConnection().WhenConnected([this, RequestId](int32 Code)
	{
		if (!InFlight.IsSet() || InFlight->RequestId != RequestId)
		{
			return;
		}
		if (!ONEstore::IsSuccess(Code))
		{
			OnQueryBlocked(Code, ONEstore::DescribeResponseCode(Code));
			return;
		}
		if (!FONEstoreJavaBridge::Get().QueryProductDetails(RequestId, InFlight->OfferIds))
		{
			FailQuery(static_cast<int32>(EONEstoreResponseCode::PluginLaunchFailed), TEXT("queryProductDetailsAsync could not be invoked"));
		}
	});
}

void FOnlineStoreONEstoreV2::OnQueryBlocked(int32 Code, const FString& Message)
{
	const EONEstoreResponseCode Response = static_cast<EONEstoreResponseCode>(Code);
	const bool bResolvable = Response == EONEstoreResponseCode::NeedLogin || Response == EONEstoreResponseCode::NeedUpdate;

	if (bResolvable && Subsystem->GetSettings().bAutoResolveLoginAndUpdate && !InFlight->bRetriedAfterResolve)
	{
		InFlight->bRetriedAfterResolve = true;
		const int32 RequestId = InFlight->RequestId;
		Subsystem->ResolveLoginOrUpdate(Code, [this, RequestId, Code, Message](bool bConnected)
		{
			if (!InFlight.IsSet() || InFlight->RequestId != RequestId)
			{
				return;
			}
			if (bConnected)
			{
				StartQuery();
			}
			else
			{
				FailQuery(Code, Message);
			}
		});
		return;
	}

	FailQuery(Code, Message);
}

void FOnlineStoreONEstoreV2::FailQuery(int32 Code, const FString& Message)
{
	const FString Error = FString::Printf(TEXT("%s: %s"), *ONEstore::MakeErrorRaw(Code), *Message);
	UE_LOG_ONLINE_STOREV2(Warning, TEXT("FOnlineStoreONEstoreV2: query failed %s"), *Error);
	const TArray<FUniqueOfferId> RequestedIds = InFlight->OfferIds;
	CompleteQuery(false, RequestedIds, Error);
	TriggerOnQueryForAvailablePurchasesCompleteDelegates(false);
}

void FOnlineStoreONEstoreV2::CompleteQuery(bool bSuccess, const TArray<FUniqueOfferId>& FoundIds, const FString& Error)
{
	FQuery Finished = MoveTemp(InFlight.GetValue());
	InFlight.Reset();

	// Start the coalesced query before running delegates so a QueryOffersById() issued from a delegate
	// coalesces correctly instead of racing with it.
	if (Pending.IsSet())
	{
		InFlight = MoveTemp(Pending.GetValue());
		Pending.Reset();
		StartQuery();
	}

	for (const FOnQueryOnlineStoreOffersComplete& Delegate : Finished.Delegates)
	{
		Delegate.ExecuteIfBound(bSuccess, FoundIds, Error);
	}
}

void FOnlineStoreONEstoreV2::HandleProductDetailsResponse(int32 RequestId, int32 Code, const FString& Message, const TArray<FONEstoreProductData>& Products)
{
	if (!InFlight.IsSet() || InFlight->RequestId != RequestId)
	{
		UE_LOG_ONLINE_STOREV2(Verbose, TEXT("FOnlineStoreONEstoreV2: ignoring stale product details response (request %d)"), RequestId);
		return;
	}

	if (ONEstore::IsSuccess(Code))
	{
		TArray<FUniqueOfferId> FoundIds;
		FoundIds.Reserve(Products.Num());
		for (const FONEstoreProductData& Product : Products)
		{
			TSharedRef<FOnlineStoreOffer> Offer = ONEstore::BuildOffer(Product);
			UE_LOG_ONLINE_STOREV2(Verbose, TEXT("Offer %s type=%s title=%s price=%s (%lld %s)"),
				*Offer->OfferId, ONEstore::ProductTypeToString(Product.Type), *Offer->Title.ToString(), *Offer->PriceText.ToString(), Offer->NumericPrice, *Offer->CurrencyCode);
			CachedOffers.Add(Offer->OfferId, Offer);
			FoundIds.Add(Offer->OfferId);
		}
		UE_LOG_ONLINE_STOREV2(Log, TEXT("FOnlineStoreONEstoreV2: %d/%d offers found"), FoundIds.Num(), InFlight->OfferIds.Num());
		CompleteQuery(true, FoundIds, FString());
		TriggerOnQueryForAvailablePurchasesCompleteDelegates(true);
		return;
	}

	OnQueryBlocked(Code, Message);
}

EONEstoreProductType FOnlineStoreONEstoreV2::GetCachedProductType(const FUniqueOfferId& OfferId) const
{
	if (const TSharedRef<FOnlineStoreOffer>* Offer = CachedOffers.Find(OfferId))
	{
		return ONEstore::GetOfferProductType(**Offer);
	}
	return EONEstoreProductType::Unknown;
}

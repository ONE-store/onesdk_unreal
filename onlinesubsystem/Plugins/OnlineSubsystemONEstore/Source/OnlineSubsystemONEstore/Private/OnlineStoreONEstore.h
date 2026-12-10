// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "Interfaces/OnlineStoreInterfaceV2.h"
#include "ONEstoreOnlineTypes.h"
#include "OnlineSubsystemONEstorePackage.h"

class FOnlineSubsystemONEstore;
struct FONEstoreProductData;

/**
 * IOnlineStoreV2 for ONE store. QueryOffersById() runs one queryProductDetailsAsync(ALL) call;
 * concurrent queries are coalesced into a single follow-up request instead of failing.
 */
class FOnlineStoreONEstoreV2 : public IOnlineStoreV2
{
public:
	//~ Begin IOnlineStoreV2 Interface
	virtual void QueryCategories(const FUniqueNetId& UserId, const FOnQueryOnlineStoreCategoriesComplete& Delegate) override;
	virtual void GetCategories(TArray<FOnlineStoreCategory>& OutCategories) const override;
	virtual void QueryOffersByFilter(const FUniqueNetId& UserId, const FOnlineStoreFilter& Filter, const FOnQueryOnlineStoreOffersComplete& Delegate) override;
	virtual void QueryOffersById(const FUniqueNetId& UserId, const TArray<FUniqueOfferId>& OfferIds, const FOnQueryOnlineStoreOffersComplete& Delegate) override;
	virtual void GetOffers(TArray<FOnlineStoreOfferRef>& OutOffers) const override;
	virtual TSharedPtr<FOnlineStoreOffer> GetOffer(const FUniqueOfferId& OfferId) const override;
	//~ End IOnlineStoreV2 Interface

PACKAGE_SCOPE:

	explicit FOnlineStoreONEstoreV2(FOnlineSubsystemONEstore* InSubsystem);

	/** nativeProductDetailsResponse, already on the game thread. */
	void HandleProductDetailsResponse(int32 RequestId, int32 Code, const FString& Message, const TArray<FONEstoreProductData>& Products);

	/** Product type recorded in the cached offer's DynamicFields, Unknown when the offer was never queried. */
	EONEstoreProductType GetCachedProductType(const FUniqueOfferId& OfferId) const;

private:
	struct FQuery
	{
		int32 RequestId = 0;
		TArray<FUniqueOfferId> OfferIds;
		TArray<FOnQueryOnlineStoreOffersComplete> Delegates;
		bool bRetriedAfterResolve = false;
	};

	void StartQuery();
	void OnQueryBlocked(int32 Code, const FString& Message);
	void FailQuery(int32 Code, const FString& Message);
	void CompleteQuery(bool bSuccess, const TArray<FUniqueOfferId>& FoundIds, const FString& Error);

	FOnlineSubsystemONEstore* Subsystem;
	TMap<FUniqueOfferId, TSharedRef<FOnlineStoreOffer>> CachedOffers;
	TOptional<FQuery> InFlight;
	TOptional<FQuery> Pending;
};

typedef TSharedPtr<FOnlineStoreONEstoreV2, ESPMode::ThreadSafe> FOnlineStoreONEstoreV2Ptr;

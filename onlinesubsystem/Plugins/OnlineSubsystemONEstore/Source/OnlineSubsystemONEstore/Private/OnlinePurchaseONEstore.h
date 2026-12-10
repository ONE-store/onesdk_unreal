// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "Interfaces/OnlinePurchaseInterface.h"
#include "ONEstoreOnlineTypes.h"
#include "OnlineSubsystemONEstoreTypes.h"
#include "OnlineSubsystemONEstorePackage.h"

class FOnlineSubsystemONEstore;

/**
 * IOnlinePurchase for ONE store.
 *
 * - One checkout at a time; every PurchasesUpdatedListener event reaches HandlePurchasesUpdated():
 *   events matching the checkout complete it, everything else becomes a known receipt and raises
 *   OnUnexpectedPurchaseReceipt when it is redeemable.
 * - Receipts: TransactionId == LineItem.UniqueId == purchaseToken. ValidationInfo (PURCHASED only)
 *   carries productType + base64 purchaseData + signature (see FONEstoreReceiptValidationInfo).
 * - FinalizePurchase() consumes in-app products and acknowledges subscriptions; the decision is taken
 *   on the Java side from the type hint parsed out of ValidationInfo.
 */
class FOnlinePurchaseONEstore : public IOnlinePurchase
{
public:
	//~ Begin IOnlinePurchase Interface
	virtual bool IsAllowedToPurchase(const FUniqueNetId& UserId) override;
	virtual bool IsAllowedToPurchase(const FUniqueNetId& UserId, FOnlineError& Error) override;
	virtual void Checkout(const FUniqueNetId& UserId, const FPurchaseCheckoutRequest& CheckoutRequest, const FOnPurchaseCheckoutComplete& Delegate) override;
	virtual void Checkout(const FUniqueNetId& UserId, const FPurchaseCheckoutRequest& CheckoutRequest, const FOnPurchaseReceiptlessCheckoutComplete& Delegate) override;
	virtual void FinalizePurchase(const FUniqueNetId& UserId, const FString& ReceiptId) override;
	virtual void FinalizePurchase(const FUniqueNetId& UserId, const FString& ReceiptId, const FString& ReceiptInfo) override;
	virtual void RedeemCode(const FUniqueNetId& UserId, const FRedeemCodeRequest& RedeemCodeRequest, const FOnPurchaseRedeemCodeComplete& Delegate) override;
	virtual void QueryReceipts(const FUniqueNetId& UserId, bool bRestoreReceipts, const FOnQueryReceiptsComplete& Delegate) override;
	virtual void GetReceipts(const FUniqueNetId& UserId, TArray<FPurchaseReceipt>& OutReceipts) const override;
	virtual void FinalizeReceiptValidationInfo(const FUniqueNetId& UserId, FString& InReceiptValidationInfo, const FOnFinalizeReceiptValidationInfoComplete& Delegate) override;
	//~ End IOnlinePurchase Interface

PACKAGE_SCOPE:

	explicit FOnlinePurchaseONEstore(FOnlineSubsystemONEstore* InSubsystem);

	/** Checkout watchdog. */
	void Tick(float DeltaSeconds);

	bool HasCheckoutInProgress() const { return InProgress.IsValid(); }

	/** Resume-time re-query: refreshes known receipts and raises OnUnexpectedPurchaseReceipt for newly redeemable ones. Never shows UI. */
	void QueryReceiptsInternal();

	/** Purchase token of a known subscription receipt for the given offer, empty when none. */
	FString FindSubscriptionToken(const FUniqueOfferId& OfferId) const;

	void DumpReceipts(FOutputDevice& Ar) const;

	// --- native callbacks, already on the game thread
	void HandlePurchasesUpdated(int32 Code, const FString& Message, const TArray<FONEstoreTransactionData>& Transactions);
	void HandleQueryPurchasesResponse(int32 RequestId, int32 Code, const FString& Message, const TArray<FONEstoreTransactionData>& Transactions);
	void HandleFinalizeResponse(EONEstoreFinalizeKind Kind, int32 Code, const FString& Message, const FString& PurchaseToken);

private:
	struct FInProgressTransaction
	{
		FInProgressTransaction(const FPurchaseCheckoutRequest& InRequest, const FUniqueNetId& InUserId, const FOnPurchaseCheckoutComplete& InDelegate);

		FPurchaseCheckoutRequest Request;
		FUniqueNetIdRef UserId;
		FOnPurchaseCheckoutComplete Delegate;
		FString ProductId;
		int32 Quantity = 1;
		EONEstoreProductType TypeHint = EONEstoreProductType::Unknown;
		bool bRetriedAfterResolve = false;
		double StartTime = 0.0;
	};

	struct FKnownReceipt
	{
		FKnownReceipt(const FONEstoreTransactionData& InData, EPurchaseTransactionState InState, const TSharedRef<FPurchaseReceipt>& InReceipt)
			: Data(InData), State(InState), Receipt(InReceipt)
		{
		}

		FONEstoreTransactionData Data;
		EPurchaseTransactionState State;
		TSharedRef<FPurchaseReceipt> Receipt;
	};

	struct FReceiptsQuery
	{
		int32 RequestId = 0;
		TArray<FOnQueryReceiptsComplete> Delegates;
		bool bInternal = false;
		bool bRetriedAfterResolve = false;
		/** Purchases consumed while this query was in flight. Its response can be older than the consume and still list them. */
		TSet<FString> ConsumedTokens;
	};

	// checkout
	void LaunchInProgress();
	void OnInProgressBlocked(int32 Code, const FString& Message);
	void CompleteInProgress(EPurchaseTransactionState State, int32 Code, const FString& Message, const FONEstoreTransactionData* Data);
	void FailCheckoutImmediately(const FPurchaseCheckoutRequest& Request, const FOnPurchaseCheckoutComplete& Delegate, EPurchaseTransactionState State, int32 Code, const FString& Message);
	void HandleOutOfBandTransaction(const FONEstoreTransactionData& Data);

	// receipts
	void StartReceiptsQuery();
	void OnReceiptsBlocked(int32 Code, const FString& Message);
	void CompleteReceiptsQuery(bool bSuccess, int32 Code, const FString& Message);

	// receipt construction / cache
	TSharedRef<FPurchaseReceipt> MakeReceipt(const FONEstoreTransactionData& Data, EPurchaseTransactionState State) const;
	static TSharedRef<FPurchaseReceipt> MakeRequestReceipt(const FPurchaseCheckoutRequest& Request, EPurchaseTransactionState State, const FString& TransactionId);
	FString BuildValidationInfo(const FONEstoreTransactionData& Data) const;
	/** Insert or update (a purchased receipt is never replaced by one that is not purchased). Returns true when the token became redeemable by this call. */
	bool UpsertKnown(const FONEstoreTransactionData& Data, EPurchaseTransactionState State);
	void RemoveKnown(const FString& PurchaseToken);

	FOnlineSubsystemONEstore* Subsystem;
	TSharedPtr<FInProgressTransaction> InProgress;
	TMap<FString, FKnownReceipt> KnownTransactions;
	TArray<FString> KnownOrder;
	TOptional<FReceiptsQuery> ReceiptsInFlight;
	TSet<FString> PendingFinalize;
	bool bDisableLocalAcknowledgeAndConsume = false;
};

typedef TSharedPtr<FOnlinePurchaseONEstore, ESPMode::ThreadSafe> FOnlinePurchaseONEstorePtr;

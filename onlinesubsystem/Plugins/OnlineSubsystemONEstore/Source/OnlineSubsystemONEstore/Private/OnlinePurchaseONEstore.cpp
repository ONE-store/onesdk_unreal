// Copyright One store Co., Ltd.

#include "OnlinePurchaseONEstore.h"
#include "OnlineSubsystemONEstore.h"
#include "OnlineStoreONEstore.h"
#include "OnlineIdentityONEstore.h"
#include "ONEstoreConnection.h"
#include "ONEstoreJavaBridge.h"
#include "ONEstoreRuntimeSettings.h"
#include "Misc/OutputDevice.h"

namespace
{
	// FPurchaseCheckoutRequest::AdditionalCheckoutProperties keys understood by ONE store.
	const TCHAR* const PropDeveloperPayload    = TEXT("developerPayload");
	const TCHAR* const PropProductName         = TEXT("productName");
	const TCHAR* const PropPromotionApplicable = TEXT("promotionApplicable");
	const TCHAR* const PropOldPurchaseToken    = TEXT("oldPurchaseToken");
	const TCHAR* const PropProrationMode       = TEXT("prorationMode");

	bool IsResolvable(int32 Code)
	{
		const EONEstoreResponseCode Response = static_cast<EONEstoreResponseCode>(Code);
		return Response == EONEstoreResponseCode::NeedLogin || Response == EONEstoreResponseCode::NeedUpdate;
	}

	/** Only a purchased transaction is granted and kept as a known receipt. A canceled or refunded purchase is dropped. */
	bool IsRedeemableState(EPurchaseTransactionState State)
	{
		return State == EPurchaseTransactionState::Purchased;
	}
}

// -------------------------------------------------------------------- FInProgressTransaction

FOnlinePurchaseONEstore::FInProgressTransaction::FInProgressTransaction(const FPurchaseCheckoutRequest& InRequest, const FUniqueNetId& InUserId, const FOnPurchaseCheckoutComplete& InDelegate)
	: Request(InRequest)
	, UserId(InUserId.AsShared())
	, Delegate(InDelegate)
{
	if (Request.PurchaseOffers.Num() > 0)
	{
		ProductId = Request.PurchaseOffers[0].OfferId;
		Quantity = FMath::Max(1, Request.PurchaseOffers[0].Quantity);
	}
}

// -------------------------------------------------------------------- FOnlinePurchaseONEstore

FOnlinePurchaseONEstore::FOnlinePurchaseONEstore(FOnlineSubsystemONEstore* InSubsystem)
	: Subsystem(InSubsystem)
{
	check(Subsystem != nullptr);
	bDisableLocalAcknowledgeAndConsume = Subsystem->GetSettings().bDisableLocalAcknowledgeAndConsume;
}

bool FOnlinePurchaseONEstore::IsAllowedToPurchase(const FUniqueNetId& UserId)
{
	FOnlineError Unused;
	return IsAllowedToPurchase(UserId, Unused);
}

bool FOnlinePurchaseONEstore::IsAllowedToPurchase(const FUniqueNetId& UserId, FOnlineError& Error)
{
	const FONEstoreConnection& Connection = Subsystem->GetConnection();
	if (!FONEstoreJavaBridge::Get().IsAvailable())
	{
		Error = ONEstore::MakeError(static_cast<int32>(EONEstoreResponseCode::PluginNotAvailable), TEXT("ONE store IAP is not available on this platform"));
	}
	else if (!Connection.IsConnected())
	{
		Error = ONEstore::MakeError(static_cast<int32>(EONEstoreResponseCode::PluginNotConnected), TEXT("Not connected to the ONE store purchase client"));
	}
	else if (Connection.NeedsLogin())
	{
		Error = ONEstore::MakeError(static_cast<int32>(EONEstoreResponseCode::NeedLogin), TEXT("ONE store login is required"));
	}
	else if (Connection.NeedsUpdate())
	{
		Error = ONEstore::MakeError(static_cast<int32>(EONEstoreResponseCode::NeedUpdate), TEXT("ONE store service update is required"));
	}
	else
	{
		Error = ONEstore::MakeError(static_cast<int32>(EONEstoreResponseCode::Ok), FString());
	}
	return Error.bSucceeded;
}

// -------------------------------------------------------------------- checkout

void FOnlinePurchaseONEstore::Checkout(const FUniqueNetId& UserId, const FPurchaseCheckoutRequest& CheckoutRequest, const FOnPurchaseCheckoutComplete& Delegate)
{
	if (CheckoutRequest.PurchaseOffers.Num() != 1)
	{
		FailCheckoutImmediately(CheckoutRequest, Delegate, EPurchaseTransactionState::Failed,
			static_cast<int32>(EONEstoreResponseCode::PluginInvalidParams), TEXT("ONE store supports exactly one offer per checkout"));
		return;
	}
	if (InProgress.IsValid())
	{
		FailCheckoutImmediately(CheckoutRequest, Delegate, EPurchaseTransactionState::Failed,
			static_cast<int32>(EONEstoreResponseCode::PluginAlreadyPending), TEXT("A checkout is already in progress"));
		return;
	}

	InProgress = MakeShared<FInProgressTransaction>(CheckoutRequest, UserId, Delegate);
	InProgress->StartTime = FPlatformTime::Seconds();
	if (FOnlineStoreONEstoreV2Ptr Store = Subsystem->GetStoreONEstore())
	{
		InProgress->TypeHint = Store->GetCachedProductType(InProgress->ProductId);
	}

	UE_LOG_ONLINE_PURCHASE(Log, TEXT("FOnlinePurchaseONEstore::Checkout %s x%d (type hint %s)"),
		*InProgress->ProductId, InProgress->Quantity, ONEstore::ProductTypeToString(InProgress->TypeHint));

	LaunchInProgress();
}

void FOnlinePurchaseONEstore::Checkout(const FUniqueNetId& UserId, const FPurchaseCheckoutRequest& CheckoutRequest, const FOnPurchaseReceiptlessCheckoutComplete& Delegate)
{
	Subsystem->ExecuteNextTick([Delegate]()
	{
		Delegate.ExecuteIfBound(FOnlineError(EOnlineErrorResult::NotImplemented));
	});
}

void FOnlinePurchaseONEstore::FailCheckoutImmediately(const FPurchaseCheckoutRequest& Request, const FOnPurchaseCheckoutComplete& Delegate, EPurchaseTransactionState State, int32 Code, const FString& Message)
{
	UE_LOG_ONLINE_PURCHASE(Warning, TEXT("FOnlinePurchaseONEstore::Checkout rejected: %s"), *Message);
	const FOnlineError Error = ONEstore::MakePurchaseError(State, Code, Message);
	const TSharedRef<FPurchaseReceipt> Receipt = MakeRequestReceipt(Request, State, FString());
	Subsystem->ExecuteNextTick([Delegate, Error, Receipt]()
	{
		Delegate.ExecuteIfBound(Error, Receipt);
	});
}

void FOnlinePurchaseONEstore::LaunchInProgress()
{
	TWeakPtr<FInProgressTransaction> WeakTransaction = InProgress;
	Subsystem->GetConnection().WhenConnected([this, WeakTransaction](int32 Code)
	{
		TSharedPtr<FInProgressTransaction> Transaction = WeakTransaction.Pin();
		if (!Transaction.IsValid() || Transaction != InProgress)
		{
			return;
		}
		if (!ONEstore::IsSuccess(Code))
		{
			OnInProgressBlocked(Code, ONEstore::DescribeResponseCode(Code));
			return;
		}

		const TMap<FString, FString>& Props = Transaction->Request.AdditionalCheckoutProperties;
		auto GetProp = [&Props](const TCHAR* Key) -> FString
		{
			const FString* Value = Props.Find(Key);
			return Value ? *Value : FString();
		};

		FONEstorePurchaseFlowParams Params;
		Params.ProductId = Transaction->ProductId;
		Params.TypeHint = Transaction->TypeHint;
		Params.Quantity = Transaction->Quantity;
		Params.DeveloperPayload = GetProp(PropDeveloperPayload);
		Params.ProductName = GetProp(PropProductName);
		Params.OldPurchaseToken = GetProp(PropOldPurchaseToken);
		Params.ProrationMode = FCString::Atoi(*GetProp(PropProrationMode));
		Params.bPromotionApplicable = GetProp(PropPromotionApplicable).ToBool();
		if (Transaction->Request.AccountId.IsSet())
		{
			Params.GameUserId = Transaction->Request.AccountId.GetValue();
		}
		else if (FOnlineIdentityONEstorePtr Identity = Subsystem->GetIdentityONEstore())
		{
			Params.GameUserId = Identity->GetGameUserId();
		}

		if (!FONEstoreJavaBridge::Get().LaunchPurchaseFlow(Params))
		{
			CompleteInProgress(EPurchaseTransactionState::Failed, static_cast<int32>(EONEstoreResponseCode::PluginLaunchFailed), TEXT("launchPurchaseFlow could not be invoked"), nullptr);
		}
	});
}

void FOnlinePurchaseONEstore::OnInProgressBlocked(int32 Code, const FString& Message)
{
	if (!InProgress.IsValid())
	{
		return;
	}

	if (IsResolvable(Code) && Subsystem->GetSettings().bAutoResolveLoginAndUpdate && !InProgress->bRetriedAfterResolve)
	{
		InProgress->bRetriedAfterResolve = true;
		TWeakPtr<FInProgressTransaction> WeakTransaction = InProgress;
		Subsystem->ResolveLoginOrUpdate(Code, [this, WeakTransaction, Code, Message](bool bConnected)
		{
			TSharedPtr<FInProgressTransaction> Transaction = WeakTransaction.Pin();
			if (!Transaction.IsValid() || Transaction != InProgress)
			{
				return;
			}
			if (bConnected)
			{
				LaunchInProgress();
			}
			else
			{
				CompleteInProgress(EPurchaseTransactionState::NotAllowed, Code, Message, nullptr);
			}
		});
		return;
	}

	CompleteInProgress(ONEstore::ToTransactionState(Code, EONEstorePurchaseState::Unspecified), Code, Message, nullptr);
}

void FOnlinePurchaseONEstore::CompleteInProgress(EPurchaseTransactionState State, int32 Code, const FString& Message, const FONEstoreTransactionData* Data)
{
	TSharedPtr<FInProgressTransaction> Transaction = InProgress;
	InProgress.Reset();
	if (!Transaction.IsValid())
	{
		return;
	}

	const bool bStore = Data != nullptr && IsRedeemableState(State);
	TSharedRef<FPurchaseReceipt> Receipt = bStore
		? MakeReceipt(*Data, State)
		: MakeRequestReceipt(Transaction->Request, State, Data ? Data->PurchaseToken : FString());
	if (bStore)
	{
		UpsertKnown(*Data, State);
	}

	const FOnlineError Error = ONEstore::MakePurchaseError(State, Code, Message);
	UE_LOG_ONLINE_PURCHASE(Log, TEXT("FOnlinePurchaseONEstore: checkout %s -> %s (%s) %s"),
		*Transaction->ProductId, ONEstore::LexToString(State), *ONEstore::DescribeResponseCode(Code), Data ? *Data->ToDebugString() : TEXT(""));

	Transaction->Delegate.ExecuteIfBound(Error, Receipt);
}

void FOnlinePurchaseONEstore::HandlePurchasesUpdated(int32 Code, const FString& Message, const TArray<FONEstoreTransactionData>& Transactions)
{
	int32 MatchedIndex = INDEX_NONE;

	if (InProgress.IsValid())
	{
		const FString& ExpectedProductId = InProgress->ProductId;
		MatchedIndex = Transactions.IndexOfByPredicate([&ExpectedProductId](const FONEstoreTransactionData& Tx)
		{
			return Tx.ProductId == ExpectedProductId;
		});

		// A result with no purchase data (cancel, error) always belongs to the checkout in progress.
		const bool bBelongsToCheckout = MatchedIndex != INDEX_NONE || Transactions.IsEmpty();
		if (bBelongsToCheckout)
		{
			if (IsResolvable(Code) && Subsystem->GetSettings().bAutoResolveLoginAndUpdate && !InProgress->bRetriedAfterResolve)
			{
				OnInProgressBlocked(Code, Message);
				return;
			}
			const FONEstoreTransactionData* Data = MatchedIndex != INDEX_NONE ? &Transactions[MatchedIndex] : nullptr;
			const EONEstorePurchaseState PurchaseState = Data ? Data->PurchaseState : EONEstorePurchaseState::Unspecified;
			CompleteInProgress(ONEstore::ToTransactionState(Code, PurchaseState), Code, Message, Data);
		}
	}
	else if (!ONEstore::IsSuccess(Code))
	{
		UE_LOG_ONLINE_PURCHASE(Warning, TEXT("FOnlinePurchaseONEstore: purchase update %s with no checkout in progress: %s"), *ONEstore::DescribeResponseCode(Code), *Message);
	}

	if (ONEstore::IsSuccess(Code))
	{
		for (int32 Index = 0; Index < Transactions.Num(); ++Index)
		{
			if (Index != MatchedIndex)
			{
				HandleOutOfBandTransaction(Transactions[Index]);
			}
		}
	}
}

void FOnlinePurchaseONEstore::HandleOutOfBandTransaction(const FONEstoreTransactionData& Data)
{
	const EPurchaseTransactionState State = ONEstore::ToTransactionState(0, Data.PurchaseState);
	if (!IsRedeemableState(State) || !Data.IsValid())
	{
		return;
	}

	UE_LOG_ONLINE_PURCHASE(Log, TEXT("FOnlinePurchaseONEstore: out-of-band purchase %s -> %s"), *Data.ToDebugString(), ONEstore::LexToString(State));
	if (UpsertKnown(Data, State))
	{
		if (FOnlineIdentityONEstorePtr Identity = Subsystem->GetIdentityONEstore())
		{
			TriggerOnUnexpectedPurchaseReceiptDelegates(*Identity->GetLocalUserId());
		}
	}
}

// -------------------------------------------------------------------- finalize

void FOnlinePurchaseONEstore::FinalizePurchase(const FUniqueNetId& UserId, const FString& ReceiptId)
{
	FString ValidationInfo;
	if (const FKnownReceipt* Known = KnownTransactions.Find(ReceiptId))
	{
		const FPurchaseReceipt& Receipt = *Known->Receipt;
		if (Receipt.ReceiptOffers.Num() > 0 && Receipt.ReceiptOffers[0].LineItems.Num() > 0)
		{
			ValidationInfo = Receipt.ReceiptOffers[0].LineItems[0].ValidationInfo;
		}
	}
	FinalizePurchase(UserId, ReceiptId, ValidationInfo);
}

void FOnlinePurchaseONEstore::FinalizePurchase(const FUniqueNetId& UserId, const FString& ReceiptId, const FString& ReceiptInfo)
{
	if (bDisableLocalAcknowledgeAndConsume)
	{
		UE_LOG_ONLINE_PURCHASE(Log, TEXT("FOnlinePurchaseONEstore::FinalizePurchase skipped for %s (bDisableLocalAcknowledgeAndConsume)"), *ReceiptId);
		return;
	}
	if (ReceiptId.IsEmpty())
	{
		UE_LOG_ONLINE_PURCHASE(Warning, TEXT("FOnlinePurchaseONEstore::FinalizePurchase called with an empty receipt id"));
		return;
	}
	if (PendingFinalize.Contains(ReceiptId))
	{
		UE_LOG_ONLINE_PURCHASE(Log, TEXT("FOnlinePurchaseONEstore::FinalizePurchase already pending for %s"), *ReceiptId);
		return;
	}

	EONEstoreProductType TypeHint = EONEstoreProductType::Unknown;
	FONEstoreReceiptValidationInfo Info;
	if (FONEstoreReceiptValidationInfo::TryParse(ReceiptInfo, Info))
	{
		TypeHint = ONEstore::ProductTypeFromString(Info.ProductType);
	}
	if (TypeHint == EONEstoreProductType::Unknown)
	{
		if (const FKnownReceipt* Known = KnownTransactions.Find(ReceiptId))
		{
			TypeHint = Known->Data.Type;
			if (TypeHint == EONEstoreProductType::Unknown)
			{
				if (FOnlineStoreONEstoreV2Ptr Store = Subsystem->GetStoreONEstore())
				{
					TypeHint = Store->GetCachedProductType(Known->Data.ProductId);
				}
			}
		}
	}

	UE_LOG_ONLINE_PURCHASE(Log, TEXT("FOnlinePurchaseONEstore::FinalizePurchase %s (type hint %s)"), *ReceiptId, ONEstore::ProductTypeToString(TypeHint));
	PendingFinalize.Add(ReceiptId);

	Subsystem->GetConnection().WhenConnected([this, ReceiptId, TypeHint](int32 Code)
	{
		// Failures before the SDK call have no native answer: report them through the same delegate
		const EONEstoreFinalizeKind Kind = TypeHint == EONEstoreProductType::Subscription ? EONEstoreFinalizeKind::Acknowledge : EONEstoreFinalizeKind::Consume;
		if (!ONEstore::IsSuccess(Code))
		{
			PendingFinalize.Remove(ReceiptId);
			UE_LOG_ONLINE_PURCHASE(Warning, TEXT("FOnlinePurchaseONEstore::FinalizePurchase %s aborted: %s"), *ReceiptId, *ONEstore::DescribeResponseCode(Code));
			Subsystem->OnFinalizeComplete().Broadcast(Kind, Code, ONEstore::DescribeResponseCode(Code), ReceiptId);
			return;
		}
		if (!FONEstoreJavaBridge::Get().FinalizePurchase(ReceiptId, TypeHint))
		{
			PendingFinalize.Remove(ReceiptId);
			UE_LOG_ONLINE_PURCHASE(Warning, TEXT("FOnlinePurchaseONEstore::FinalizePurchase %s: finalizePurchase could not be invoked"), *ReceiptId);
			Subsystem->OnFinalizeComplete().Broadcast(Kind, static_cast<int32>(EONEstoreResponseCode::PluginLaunchFailed), TEXT("finalizePurchase could not be invoked"), ReceiptId);
		}
	});
}

void FOnlinePurchaseONEstore::HandleFinalizeResponse(EONEstoreFinalizeKind Kind, int32 Code, const FString& Message, const FString& PurchaseToken)
{
	PendingFinalize.Remove(PurchaseToken);

	const bool bConsume = Kind == EONEstoreFinalizeKind::Consume;
	// ITEM_NOT_OWNED after a consume means it was consumed already (e.g. on another launch): treat as done.
	const bool bSuccess = ONEstore::IsSuccess(Code) || (bConsume && Code == static_cast<int32>(EONEstoreResponseCode::ItemNotOwned));

	if (!bSuccess)
	{
		UE_LOG_ONLINE_PURCHASE(Warning, TEXT("FOnlinePurchaseONEstore: %s failed for %s: %s %s"),
			bConsume ? TEXT("consume") : TEXT("acknowledge"), *PurchaseToken, *ONEstore::DescribeResponseCode(Code), *Message);
		Subsystem->OnFinalizeComplete().Broadcast(Kind, Code, Message, PurchaseToken);
		return;
	}

	if (bConsume)
	{
		UE_LOG_ONLINE_PURCHASE(Log, TEXT("FOnlinePurchaseONEstore: consumed %s"), *PurchaseToken);
		RemoveKnown(PurchaseToken);
		if (ReceiptsInFlight.IsSet())
		{
			// A purchases query sent before this consume finished can still answer with the purchase
			ReceiptsInFlight->ConsumedTokens.Add(PurchaseToken);
		}
	}
	else if (FKnownReceipt* Known = KnownTransactions.Find(PurchaseToken))
	{
		UE_LOG_ONLINE_PURCHASE(Log, TEXT("FOnlinePurchaseONEstore: acknowledged %s"), *PurchaseToken);
		Known->Data.bAcknowledged = true;
		Known->Receipt = MakeReceipt(Known->Data, Known->State);
	}
	// After the bookkeeping, so a listener that reads the receipts sees the result
	Subsystem->OnFinalizeComplete().Broadcast(Kind, static_cast<int32>(EONEstoreResponseCode::Ok), Message, PurchaseToken);
}

void FOnlinePurchaseONEstore::RedeemCode(const FUniqueNetId& UserId, const FRedeemCodeRequest& RedeemCodeRequest, const FOnPurchaseRedeemCodeComplete& Delegate)
{
	Subsystem->ExecuteNextTick([Delegate]()
	{
		Delegate.ExecuteIfBound(FOnlineError(EOnlineErrorResult::NotImplemented), MakeShared<FPurchaseReceipt>());
	});
}

void FOnlinePurchaseONEstore::FinalizeReceiptValidationInfo(const FUniqueNetId& UserId, FString& InReceiptValidationInfo, const FOnFinalizeReceiptValidationInfoComplete& Delegate)
{
	Delegate.ExecuteIfBound(FOnlineError(true), InReceiptValidationInfo);
}

// -------------------------------------------------------------------- receipts

void FOnlinePurchaseONEstore::QueryReceipts(const FUniqueNetId& UserId, bool bRestoreReceipts, const FOnQueryReceiptsComplete& Delegate)
{
	if (ReceiptsInFlight.IsSet())
	{
		ReceiptsInFlight->Delegates.Add(Delegate);
		return;
	}
	FReceiptsQuery& Query = ReceiptsInFlight.Emplace();
	Query.Delegates.Add(Delegate);
	StartReceiptsQuery();
}

void FOnlinePurchaseONEstore::QueryReceiptsInternal()
{
	if (ReceiptsInFlight.IsSet())
	{
		ReceiptsInFlight->bInternal = true;
		return;
	}
	FReceiptsQuery& Query = ReceiptsInFlight.Emplace();
	Query.bInternal = true;
	StartReceiptsQuery();
}

void FOnlinePurchaseONEstore::StartReceiptsQuery()
{
	const int32 RequestId = Subsystem->AllocateRequestId();
	ReceiptsInFlight->RequestId = RequestId;

	Subsystem->GetConnection().WhenConnected([this, RequestId](int32 Code)
	{
		if (!ReceiptsInFlight.IsSet() || ReceiptsInFlight->RequestId != RequestId)
		{
			return;
		}
		if (!ONEstore::IsSuccess(Code))
		{
			OnReceiptsBlocked(Code, ONEstore::DescribeResponseCode(Code));
			return;
		}
		if (!FONEstoreJavaBridge::Get().QueryPurchases(RequestId))
		{
			CompleteReceiptsQuery(false, static_cast<int32>(EONEstoreResponseCode::PluginLaunchFailed), TEXT("queryPurchasesAsync could not be invoked"));
		}
	});
}

void FOnlinePurchaseONEstore::OnReceiptsBlocked(int32 Code, const FString& Message)
{
	// Only user-initiated queries may open the login/update UI; the resume-time query stays silent.
	const bool bUserInitiated = ReceiptsInFlight->Delegates.Num() > 0;
	if (IsResolvable(Code) && bUserInitiated && Subsystem->GetSettings().bAutoResolveLoginAndUpdate && !ReceiptsInFlight->bRetriedAfterResolve)
	{
		ReceiptsInFlight->bRetriedAfterResolve = true;
		const int32 RequestId = ReceiptsInFlight->RequestId;
		Subsystem->ResolveLoginOrUpdate(Code, [this, RequestId, Code, Message](bool bConnected)
		{
			if (!ReceiptsInFlight.IsSet() || ReceiptsInFlight->RequestId != RequestId)
			{
				return;
			}
			if (bConnected)
			{
				StartReceiptsQuery();
			}
			else
			{
				CompleteReceiptsQuery(false, Code, Message);
			}
		});
		return;
	}
	CompleteReceiptsQuery(false, Code, Message);
}

void FOnlinePurchaseONEstore::CompleteReceiptsQuery(bool bSuccess, int32 Code, const FString& Message)
{
	FReceiptsQuery Finished = MoveTemp(ReceiptsInFlight.GetValue());
	ReceiptsInFlight.Reset();

	const FOnlineError Result = bSuccess ? FOnlineError(true) : ONEstore::MakeError(Code, Message);
	if (!bSuccess)
	{
		UE_LOG_ONLINE_PURCHASE(Warning, TEXT("FOnlinePurchaseONEstore::QueryReceipts failed: %s %s"), *ONEstore::DescribeResponseCode(Code), *Message);
	}
	for (const FOnQueryReceiptsComplete& Delegate : Finished.Delegates)
	{
		Delegate.ExecuteIfBound(Result);
	}
}

void FOnlinePurchaseONEstore::HandleQueryPurchasesResponse(int32 RequestId, int32 Code, const FString& Message, const TArray<FONEstoreTransactionData>& Transactions)
{
	if (!ReceiptsInFlight.IsSet() || ReceiptsInFlight->RequestId != RequestId)
	{
		UE_LOG_ONLINE_PURCHASE(Verbose, TEXT("FOnlinePurchaseONEstore: ignoring stale purchases response (request %d)"), RequestId);
		return;
	}

	if (!ONEstore::IsSuccess(Code))
	{
		OnReceiptsBlocked(Code, Message);
		return;
	}

	TSet<FString> PreviouslyRedeemable;
	for (const TPair<FString, FKnownReceipt>& Pair : KnownTransactions)
	{
		if (IsRedeemableState(Pair.Value.State))
		{
			PreviouslyRedeemable.Add(Pair.Key);
		}
	}

	// The query is authoritative for unconsumed purchases, except for the ones consumed while it was in flight.
	KnownTransactions.Empty();
	KnownOrder.Empty();

	TArray<FString> NewlyRedeemable;
	for (const FONEstoreTransactionData& Tx : Transactions)
	{
		const EPurchaseTransactionState State = ONEstore::ToTransactionState(0, Tx.PurchaseState);
		if (!IsRedeemableState(State) || !Tx.IsValid())
		{
			continue;
		}
		if (ReceiptsInFlight->ConsumedTokens.Contains(Tx.PurchaseToken))
		{
			// Keeping it would bring a consumed purchase back as a receipt and raise OnUnexpectedPurchaseReceipt for it
			UE_LOG_ONLINE_PURCHASE(Log, TEXT("FOnlinePurchaseONEstore: %s was consumed after the query was sent - left out of its response"), *Tx.PurchaseToken);
			continue;
		}
		UE_LOG_ONLINE_PURCHASE(Verbose, TEXT("Known receipt %s -> %s"), *Tx.ToDebugString(), ONEstore::LexToString(State));
		UpsertKnown(Tx, State);
		if (IsRedeemableState(State) && !PreviouslyRedeemable.Contains(Tx.PurchaseToken))
		{
			NewlyRedeemable.Add(Tx.PurchaseToken);
		}
	}

	const bool bInternal = ReceiptsInFlight->bInternal;
	UE_LOG_ONLINE_PURCHASE(Log, TEXT("FOnlinePurchaseONEstore: %d known receipts (%d newly redeemable)%s"), KnownOrder.Num(), NewlyRedeemable.Num(), bInternal ? TEXT(" [resume]") : TEXT(""));
	CompleteReceiptsQuery(true, 0, FString());

	if (bInternal && NewlyRedeemable.Num() > 0)
	{
		if (FOnlineIdentityONEstorePtr Identity = Subsystem->GetIdentityONEstore())
		{
			TriggerOnUnexpectedPurchaseReceiptDelegates(*Identity->GetLocalUserId());
		}
	}
}

void FOnlinePurchaseONEstore::GetReceipts(const FUniqueNetId& UserId, TArray<FPurchaseReceipt>& OutReceipts) const
{
	for (const FString& Token : KnownOrder)
	{
		if (const FKnownReceipt* Known = KnownTransactions.Find(Token))
		{
			OutReceipts.Add(*Known->Receipt);
		}
	}
}

// -------------------------------------------------------------------- watchdog / helpers

void FOnlinePurchaseONEstore::Tick(float /*DeltaSeconds*/)
{
	if (!InProgress.IsValid())
	{
		return;
	}
	const double Timeout = Subsystem->GetSettings().CheckoutTimeoutSeconds;
	if (FPlatformTime::Seconds() - InProgress->StartTime > Timeout)
	{
		UE_LOG_ONLINE_PURCHASE(Warning, TEXT("FOnlinePurchaseONEstore: checkout %s timed out after %.0f seconds"), *InProgress->ProductId, Timeout);
		CompleteInProgress(EPurchaseTransactionState::Canceled, static_cast<int32>(EONEstoreResponseCode::PluginCheckoutTimeout), TEXT("No purchase result was received"), nullptr);
	}
}

FString FOnlinePurchaseONEstore::FindSubscriptionToken(const FUniqueOfferId& OfferId) const
{
	for (const TPair<FString, FKnownReceipt>& Pair : KnownTransactions)
	{
		const FONEstoreTransactionData& Data = Pair.Value.Data;
		if (Data.ProductId == OfferId && (Data.Type == EONEstoreProductType::Subscription || Data.Type == EONEstoreProductType::Auto))
		{
			return Pair.Key;
		}
	}
	return FString();
}

void FOnlinePurchaseONEstore::DumpReceipts(FOutputDevice& Ar) const
{
	Ar.Logf(TEXT("ONEstore: %d known receipts, checkout in progress: %s"), KnownOrder.Num(), InProgress.IsValid() ? *InProgress->ProductId : TEXT("none"));
	for (const FString& Token : KnownOrder)
	{
		if (const FKnownReceipt* Known = KnownTransactions.Find(Token))
		{
			Ar.Logf(TEXT("  [%s] %s"), ONEstore::LexToString(Known->State), *Known->Data.ToDebugString());
		}
	}
}

TSharedRef<FPurchaseReceipt> FOnlinePurchaseONEstore::MakeReceipt(const FONEstoreTransactionData& Data, EPurchaseTransactionState State) const
{
	return ONEstore::BuildReceipt(Data, State, Subsystem->GetCachedStoreCode());
}

TSharedRef<FPurchaseReceipt> FOnlinePurchaseONEstore::MakeRequestReceipt(const FPurchaseCheckoutRequest& Request, EPurchaseTransactionState State, const FString& TransactionId)
{
	return ONEstore::BuildRequestReceipt(Request, State, TransactionId);
}

FString FOnlinePurchaseONEstore::BuildValidationInfo(const FONEstoreTransactionData& Data) const
{
	return ONEstore::BuildValidationInfo(Data, Subsystem->GetCachedStoreCode());
}

bool FOnlinePurchaseONEstore::UpsertKnown(const FONEstoreTransactionData& Data, EPurchaseTransactionState State)
{
	if (FKnownReceipt* Existing = KnownTransactions.Find(Data.PurchaseToken))
	{
		if (IsRedeemableState(Existing->State) && !IsRedeemableState(State))
		{
			// Never replace a purchased receipt with one that is not purchased.
			return false;
		}
		const bool bBecameRedeemable = !IsRedeemableState(Existing->State) && IsRedeemableState(State);
		Existing->Data = Data;
		Existing->State = State;
		Existing->Receipt = MakeReceipt(Data, State);
		return bBecameRedeemable;
	}

	KnownTransactions.Add(Data.PurchaseToken, FKnownReceipt(Data, State, MakeReceipt(Data, State)));
	KnownOrder.Add(Data.PurchaseToken);
	return IsRedeemableState(State);
}

void FOnlinePurchaseONEstore::RemoveKnown(const FString& PurchaseToken)
{
	KnownTransactions.Remove(PurchaseToken);
	KnownOrder.Remove(PurchaseToken);
}

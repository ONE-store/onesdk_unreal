// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "OneSdkPurchase.h"
#include "SampleProductRow.h"
#include "SamplePurchaseSubsystem.generated.h"

class UDataTable;
class UIAPSaveGame;

/** Test options added to a purchase request - changed by the 구매 옵션 (purchase options) buttons of the purchase test screen */
struct FSamplePurchaseOptions
{
	/** Quantity (INAPP) */
	int32 Quantity = 1;

	/** Subscription change - replaces another owned subscription with the one being bought */
	bool bReplaceSubscription = false;
	EOneSdkReplacementMode ReplacementMode = EOneSdkReplacementMode::WithTimeProration;

	/** ONE store - sets the product name shown on the payment screen */
	bool bOverrideProductName = false;
	/** ONE store - applies a promotion (with the game user ID) */
	bool bApplyPromotion = false;

	/** Google Play - personalized price notice (EU) */
	bool bOfferPersonalized = false;

	/** App Store - tests Ask to Buy (a purchase that needs a guardian's approval) in the sandbox. The purchase is Pending until approved */
	bool bSimulateAskToBuy = false;
};

/** Notice for the user - the screen shows it in a popup. ErrorCode is the error code to quote in support inquiries ("ONESTORE-12") */
struct FSampleNotice
{
	FString Title;
	FString Message;
	FString ErrorCode;
};

/**
 * Sample purchase manager - an example of a game integrating ONEsdk purchases.
 *
 * The purchase flow is in a GameInstance subsystem, not in a screen (widget). There is one while the app runs,
 * and it receives purchases completed outside the app (OnPurchasesUpdated) even when the shop screen is closed. Screens read the state and listen to the events.
 *
 *   Start()            once at app start - Configure → Connect → query products + process unconfirmed purchases
 *   Purchase()         purchase → grant (once) → confirm (Consume a consumable, Acknowledge anything else)
 *   RestorePurchases() restore purchases - QueryPurchases per type
 *
 * Rewards come from GoldReward of the product table (DT_Products), regardless of the store price or the product query result.
 * One confirmation request per purchase (InFlightTokens), and one grant per token (GrantedTokens in the save data).
 */
UCLASS()
class USamplePurchaseSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static USamplePurchaseSubsystem* Get(const UObject* WorldContextObject);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// ── Requests ──

	/** Once at app start - configures ONEsdk and connects. Calling it again does nothing */
	void Start();

	void Connect();

	/** Only when purchases are not used any more (app exit). The next request or Connect connects again */
	void Disconnect();

	/** Queries the products of the product table, one type at a time */
	void RefreshProducts();

	/** Restore purchases - receives the purchases of each type again and grants and confirms the unconfirmed ones */
	void RestorePurchases();

	void Purchase(const FOneSdkProductDetails& Product);

	/** Sample log that also goes to the screen log (all screens see the same record) */
	void Log(const FString& Message);

	/** Clears the screen log record - the log panels of all screens are cleared (the UE log file is not touched) */
	void ClearLog();

	// ── State ──

	/** The store ONEsdk uses - valid after Start */
	EOneSdkStore GetStore() const { return Store; }
	bool IsConnected() const { return bConnected; }
	bool IsBusy() const { return bConnecting || PendingProductQueries > 0 || PendingPurchaseQueries > 0; }
	int64 GetGold() const;

	/** Products the store returned - in product table order */
	const TArray<FOneSdkProductDetails>& GetProducts() const { return Products; }

	const FSampleProductRow* FindRow(const FString& ProductId) const;

	/** Product IDs of that type in the product table - as IDs of the store in use */
	TArray<FString> GetProductIds(EOneSdkProductType Type) const;

	/** Grants once per token - GoldReward of the product table × quantity. The Blueprint example grants with this too */
	void GrantOnce(const FOneSdkPurchaseData& Purchase);

	/** Whether the product is consumed after the grant - by the product table. An INAPP product that is not in the table counts as a consumable */
	bool IsConsumable(const FOneSdkPurchaseData& Purchase) const;

	/** The purchase of an owned (non-consumable) product or subscription. nullptr if there is none */
	const FOneSdkPurchaseData* FindOwned(const FString& ProductId) const { return Owned.Find(ProductId); }

	/** The last purchase received - used for copying the receipt and testing the extensions */
	const FOneSdkPurchaseData& GetLastPurchase() const { return LastPurchase; }
	const FOneSdkPurchaseData& GetLastSubscription() const { return LastSubscription; }

	const TArray<FString>& GetLogHistory() const { return LogHistory; }

	FSamplePurchaseOptions Options;

	// ── Events ──

	DECLARE_MULTICAST_DELEGATE_OneParam(FOnLog, const FString& /*Line*/);
	FOnLog OnLog;

	/** The log record was cleared - screens clear their log panel */
	FSimpleMulticastDelegate OnLogCleared;

	/** The connection or progress state changed - buttons are enabled or disabled */
	FSimpleMulticastDelegate OnStateChanged;

	/** The product list or the owned state changed - product cells are made again */
	FSimpleMulticastDelegate OnProductsChanged;

	DECLARE_MULTICAST_DELEGATE_OneParam(FOnGoldChanged, int64 /*Gold*/);
	FOnGoldChanged OnGoldChanged;

	DECLARE_MULTICAST_DELEGATE_OneParam(FOnNotice, const FSampleNotice& /*Notice*/);
	FOnNotice OnNotice;

private:
	void OnConnected(const FOneSdkPurchaseResult& Result);
	void OnProductDetails(const FOneSdkProductDetailsResult& Result);
	void OnPurchases(const FOneSdkPurchasesResult& Result, EOneSdkProductType Type);
	void OnPurchaseResult(const FOneSdkPurchaseResult& Result, FOneSdkProductDetails Product);
	void OnPurchasesUpdated(const FOneSdkPurchasesResult& Result);
	/** App Store promoted purchase - receives the product picked in the App Store and starts the purchase */
	void OnPromotedPurchase(const FOneSdkProductDetails& Product);
	void OnConfirmed(const FOneSdkPurchaseResult& Result, FOneSdkPurchaseData Purchase, bool bConsumed);

	/** Grants (once) if PURCHASED, and confirms if not yet confirmed */
	void HandlePurchases(const TArray<FOneSdkPurchaseData>& Purchases);

	/** StoreActionRequired - on ONE store, resolve with the extension and Retry; otherwise only a notice */
	void ResolveStoreAction(const FOneSdkPurchaseResult& Result, TFunction<void()> Retry);

	TArray<const FSampleProductRow*> GetProductRows() const;
	TArray<EOneSdkProductType> GetPurchaseTypes() const;

	void LogResult(const FString& Tag, const FOneSdkPurchaseResult& Result);
	void Notify(const FOneSdkPurchaseResult& Result);
	void SetOwned(const FOneSdkPurchaseData& Purchase);
	void SaveGame();

	UPROPERTY()
	TObjectPtr<UDataTable> ProductTable;

	UPROPERTY()
	TObjectPtr<UIAPSaveGame> SaveData;

	EOneSdkStore Store = EOneSdkStore::None;
	bool bStarted = false;
	bool bConnected = false;
	bool bConnecting = false;
	int32 PendingProductQueries = 0;
	int32 PendingPurchaseQueries = 0;

	TArray<FOneSdkProductDetails> Products;
	/** Products collected until every query has finished */
	TArray<FOneSdkProductDetails> IncomingProducts;

	TMap<FString, FOneSdkPurchaseData> Owned;
	/** Purchase tokens with a confirmation request in flight - the same purchase is not confirmed twice */
	TSet<FString> InFlightTokens;

	FOneSdkPurchaseData LastPurchase;
	FOneSdkPurchaseData LastSubscription;

	TArray<FString> LogHistory;
	FDelegateHandle PurchasesUpdatedHandle;
};

// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "OneSdkPurchaseTypes.h"
#include "PurchaseExampleBase.generated.h"

/**
 * Parent class of the Blueprint example (Content/Blueprints/BP_PurchaseExample).
 *
 * The purchase flow is in the Blueprint graph - it shows how to wire the ONEsdk Blueprint nodes (Connect, Query Product Details, Purchase, Consume, Acknowledge,
 * Query Purchases). The C++ side only gives the entry points (events) of the graph and the helpers that reach the screen and the game data.
 * The buttons of the Blueprint demo screen (UBlueprintDemoScreen) call the events.
 */
UCLASS(Abstract, Blueprintable)
class UPurchaseExampleBase : public UObject
{
	GENERATED_BODY()

public:
	// ── Entry points of the graph - called by the buttons of the Blueprint demo screen ──

	/** Connect → log the result */
	UFUNCTION(BlueprintImplementableEvent, Category = "ONEsdk Sample")
	void ConnectStore();

	/** Query Product Details → Show Products. Called once per product type */
	UFUNCTION(BlueprintImplementableEvent, Category = "ONEsdk Sample")
	void QueryProducts(const TArray<FString>& ProductIds, EOneSdkProductType Type);

	/** Purchase → grant (if purchased and not yet confirmed) → Consume a consumable, Acknowledge anything else */
	UFUNCTION(BlueprintImplementableEvent, Category = "ONEsdk Sample")
	void PurchaseProduct(const FOneSdkProductDetails& Product);

	/** Query Purchases → log the result. Called once per product type */
	UFUNCTION(BlueprintImplementableEvent, Category = "ONEsdk Sample")
	void QueryOwnedPurchases(EOneSdkProductType Type);

	// ── Helpers the graph calls ──

	/** Writes one line to the sample screen log */
	UFUNCTION(BlueprintCallable, Category = "ONEsdk Sample")
	void ExampleLog(const FString& Message);

	/** Logs the result of Connect, Purchase, Consume or Acknowledge - with the error code on failure */
	UFUNCTION(BlueprintCallable, Category = "ONEsdk Sample")
	void LogPurchaseResult(const FOneSdkPurchaseResult& Result);

	/** Logs the result of Query Product Details (one line per product) and makes the product buttons on the screen */
	UFUNCTION(BlueprintCallable, Category = "ONEsdk Sample")
	void ShowProducts(const FOneSdkProductDetailsResult& Result);

	/** Logs the result of Query Purchases - one line per purchase */
	UFUNCTION(BlueprintCallable, Category = "ONEsdk Sample")
	void LogPurchases(const FOneSdkPurchasesResult& Result);

	/** Whether the purchase has to be granted and confirmed - payment completed (Purchased) and not yet confirmed (Consume or Acknowledge) */
	UFUNCTION(BlueprintPure, Category = "ONEsdk Sample")
	bool NeedsConfirm(const FOneSdkPurchaseData& Purchase) const;

	/** Grants the reward - once per purchase (the sample purchase manager records it by purchase token). A real game grants after its server verified the receipt */
	UFUNCTION(BlueprintCallable, Category = "ONEsdk Sample")
	void GrantReward(const FOneSdkPurchaseData& Purchase);

	/** Whether the product is consumed after the grant (a consumable that can be bought again) - by the product table. Otherwise it is acknowledged */
	UFUNCTION(BlueprintPure, Category = "ONEsdk Sample")
	bool IsConsumable(const FOneSdkPurchaseData& Purchase) const;

	/** Products that Show Products received - the screen makes the product buttons */
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnProducts, const TArray<FOneSdkProductDetails>& /*Products*/);
	FOnProducts OnProducts;

	virtual UWorld* GetWorld() const override;
};

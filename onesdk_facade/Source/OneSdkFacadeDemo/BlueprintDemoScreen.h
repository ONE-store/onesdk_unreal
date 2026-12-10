// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "SampleScreenBase.h"
#include "OneSdkPurchaseTypes.h"
#include "BlueprintDemoScreen.generated.h"

class UPurchaseExampleBase;

/**
 * Blueprint demo - the same purchase flow built with ONEsdk Blueprint nodes.
 *
 * The flow is in the Blueprint graph (Content/Blueprints/BP_PurchaseExample); this screen only calls the events of the graph from its buttons.
 *
 *   [Blueprint 그래프] (graph) connect, query products, query purchases - ConnectStore, QueryProducts and QueryOwnedPurchases of the graph
 *   [상품]            (products) pressing one runs PurchaseProduct of the graph - Purchase → grant → Consume a consumable, Acknowledge anything else
 *
 * The screen frame is built in C++ like the other screens (no Widget Blueprint). Results appear in the log panel with "[Blueprint]".
 */
UCLASS()
class UBlueprintDemoScreen : public USampleScreenBase
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;
	virtual FString GetScreenTitle() const override { return TEXT("Blueprint 데모"); }
	virtual FString GetBackLabel() const override { return TEXT("홈으로"); }
	virtual void BuildContent(UVerticalBox* Content) override;

private:
	/** Has the graph query the products of the product table, one type at a time */
	void QueryProducts();

	/** Makes the product buttons from the products that Show Products of the graph passed */
	void AddProductButtons(const TArray<FOneSdkProductDetails>& Products);

	/** The object that has the Blueprint graph - this screen is its Outer */
	UPROPERTY()
	TObjectPtr<UPurchaseExampleBase> Example;

	UPROPERTY()
	TObjectPtr<UVerticalBox> ProductList;
};

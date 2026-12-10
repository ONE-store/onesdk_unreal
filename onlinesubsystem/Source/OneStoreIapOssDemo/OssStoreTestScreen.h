// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "SampleScreenBase.h"
#include "OnlineSubsystem.h"
#include "Interfaces/OnlineStoreInterfaceV2.h"
#include "Interfaces/OnlinePurchaseInterface.h"
#include "OssProductRow.h"
#include "OssStoreTestScreen.generated.h"

class UIAPSaveGame;
class UOssLicenseTestScreen;
class UOssProductCellBase;

/**
 * ONE store payment test through the Unreal Online Subsystem, laid out like the ONEsdk facade sample's ONE store screen.
 *
 *   [인앱 결제]      Online Subsystem interfaces only (IOnlineStoreV2 / IOnlinePurchase / IOnlineExternalUI):
 *                   connect -> offers (INAPP / SUBS) + unfinished receipts -> buy from a cell -> grant / finalize,
 *                   login (ShowLoginUI) and subscription management (ShowStoreUI)
 *   [원스토어 기능]   features with no OSS counterpart (IONEstoreCommerceExtensions); app license (ALC) opens its own screen
 *   [Blueprint 데모] opens L_BlueprintStock, the same flow built with the engine's In-App Purchase nodes. Those nodes call the
 *                   store only for a signed-in player (the C++ interfaces above do not ask), so the section says so while the
 *                   subsystem has none - Google Play before a Play Games sign-in
 *
 * Built without the ONE store plugin (Google Play package), the ONE store section shows a notice instead.
 */
UCLASS()
class ONESTOREIAPOSSDEMO_API UOssStoreTestScreen : public USampleScreenBase
{
	GENERATED_BODY()

public:
	/** Product table (row struct FOssProductRow): product ID, per-store IDs, type, reward, icon. Empty: /Game/IAP/DT_Products */
	UPROPERTY(EditAnywhere, Category = "IAP", meta = (RequiredAssetDataTags = "RowStructure=/Script/OneStoreIapOssDemo.OssProductRow"))
	TObjectPtr<UDataTable> ProductTable;

	/** Product cell Widget Blueprint (empty: /Game/UI/ProductItemCell, then the C++ default row). */
	UPROPERTY(EditAnywhere, Category = "IAP")
	TSubclassOf<UOssProductCellBase> ProductItemCellClass;

	/** App license (ALC) test screen. */
	UPROPERTY(EditAnywhere, Category = "ALC")
	TSubclassOf<UOssLicenseTestScreen> LicenseScreenClass;

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual FText GetScreenTitle() const override;
	virtual FText GetScreenSubtitle() const override;
	virtual bool HasBackButton() const override { return false; }
	virtual void BuildTopBarRight(UHorizontalBox* TopBar) override;
	virtual void BuildContent(UVerticalBox* Content) override;

private:
	// --- common payment (Online Subsystem)
	/** First call connects (the subsystem connects on the first offer query); later calls refresh the offers. */
	void Connect();
	void OnQueryOffersComplete(bool bWasSuccessful, const TArray<FUniqueOfferId>& OfferIds, const FString& Error);
	void QueryUnfinishedPurchases();
	void OnQueryReceiptsComplete(const FOnlineError& Result);
	void StartCheckout(const FString& OfferId);
	void OnCheckoutComplete(const FOnlineError& Result, const TSharedRef<FPurchaseReceipt>& Receipt);
	void OnUnexpectedPurchaseReceipt(const FUniqueNetId& UserId);
	void ProcessKnownReceipts();
	/** Grants once per purchase token, then FinalizePurchase (consume INAPP / acknowledge SUBS - the subsystem picks). */
	void GrantAndFinalize(const FPurchaseReceipt& Receipt);
	void RememberReceipt(const FPurchaseReceipt& Receipt);
	/** IOnlineExternalUI::ShowLoginUI - the store's own sign-in screen. */
	void ShowLoginUI();
	/** IOnlineExternalUI::ShowStoreUI - the store's subscription management screen. */
	void ShowSubscriptionUI();

	/** Rows of the product table, in table order. Empty (with a log line) when the table is missing */
	TArray<const FOssProductRow*> GetProductRows();
	/** Product IDs in the table for the online subsystem in use, in table order */
	TArray<FString> GetProductIds(TOptional<EOssProductType> Type = {});
	/** Table row for a store offer ID, nullptr when the offer is not in the table */
	const FOssProductRow* FindProductRow(const FString& OfferId);
	/** Subscription per the product table (offers not in the table count as INAPP) */
	bool IsSubscriptionOffer(const FString& OfferId);
	FName GetSubsystemName() const;

	// --- ONE store extensions
	void BuildExtensionSection(UVerticalBox* Content);
	void OpenLicenseScreen();
	void LogLastPurchasePayload();

	// --- helpers
	IOnlineStoreV2Ptr GetStore() const;
	IOnlinePurchasePtr GetPurchase() const;
	FUniqueNetIdPtr GetLocalUserId() const;
	/** True when the subsystem has a signed-in player. The engine's In-App Purchase Blueprint nodes call the store only for one. */
	bool HasSignedInPlayer() const;
	/** Shows the notice of the Blueprint section while there is no signed-in player. */
	void UpdateBlueprintNotice();
	void CreateProductCells();
	/** Marks the cells of subscriptions the user owns. */
	void UpdateCellStates();
	void OpenBlueprintDemo();
	void LogBuildInfo();
	void UpdateButtonStates();
	void LoadSave();
	void WriteSave();
	void UpdateGoldDisplay();

	UPROPERTY()
	TObjectPtr<UButton> Button_Connect;

	UPROPERTY()
	TObjectPtr<UButton> Button_QueryPurchases;

	UPROPERTY()
	TObjectPtr<UScrollBox> ScrollBox_INAPP;

	UPROPERTY()
	TObjectPtr<UScrollBox> ScrollBox_SUBS;

	UPROPERTY()
	TObjectPtr<UTextBlock> TextBlock_Gold;

	UPROPERTY()
	TObjectPtr<UTextBlock> TextBlock_BlueprintNotice;

	UPROPERTY()
	TArray<TObjectPtr<UOssProductCellBase>> ProductCells;

	UPROPERTY(Transient)
	TObjectPtr<UIAPSaveGame> Save;

	/** Last receipt per kind - used by the extension buttons. */
	TOptional<FPurchaseReceipt> LastInappReceipt;
	TOptional<FPurchaseReceipt> LastSubsReceipt;

	/** Offer IDs of the subscriptions in the current receipts. */
	TSet<FString> OwnedSubscriptions;

	bool bIsConnected = false;
	bool bQueryingOffers = false;
	bool bQueryingReceipts = false;
	bool bCheckoutInProgress = false;
	FDelegateHandle UnexpectedReceiptHandle;
	FDelegateHandle FinalizeCompleteHandle;
};

// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "SampleScreenBase.h"
#include "OneSdkPurchase.h"
#include "StoreTestScreenBase.generated.h"

class USamplePurchaseSubsystem;
struct FSampleNotice;

/**
 * Common part of the store purchase test screens - the ONE store, Google Play and App Store screens use the same frame.
 *
 * The purchase flow is in USamplePurchaseSubsystem. This screen only shows its state and passes requests on.
 *
 *   [공통 결제] (common purchase) connect, restore purchases, subscription management, copy receipt, Disconnect, SDK log + product cells (press to buy)
 *   [구매 옵션] (purchase options) quantity, subscription change + store options (derived screens fill them in BuildPurchaseOptionButtons)
 *   [스토어 익스텐션] (store extensions) filled by derived screens in BuildExtensionSection (UOneStoreExtensions, UPlayStoreExtensions, UAppStoreExtensions)
 *
 * When the store of the screen is not the one this build and run use (platform, Flavor, the adapter ONEsdk core picked), it only shows a notice and disables the buttons.
 */
UCLASS(Abstract)
class UStoreTestScreenBase : public USampleScreenBase
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual FString GetBackLabel() const override { return TEXT("홈으로"); }
	virtual void BuildTopBarRight(UHorizontalBox* TopBar) override;
	virtual void BuildContent(UVerticalBox* Content) override;

	// ── Per store ──

	/** The store this screen tests */
	virtual EOneSdkStore GetTargetStore() const PURE_VIRTUAL(UStoreTestScreenBase::GetTargetStore, return EOneSdkStore::None;);

	/** Whether this store is in the build (the Flavor on Android, the App Store on iOS) */
	virtual bool IsStoreIncluded() const PURE_VIRTUAL(UStoreTestScreenBase::IsStoreIncluded, return false;);

	virtual FLinearColor GetAccentColor() const { return FLinearColor::White; }

	/** Adds store-specific option buttons to the 구매 옵션 (purchase options) section */
	virtual void BuildPurchaseOptionButtons(UUniformGridPanel* Grid) {}

	/** Store extensions section */
	virtual void BuildExtensionSection(UVerticalBox* Content) {}

	/** Whether purchases can be made with this store now - it is in the build and ONEsdk uses its adapter */
	bool IsStoreActive() const;

	FString StoreName() const;

	USamplePurchaseSubsystem* GetPurchases() const;

	/** A button that is enabled only while the store is active */
	UButton* AddStoreButton(UUniformGridPanel* Grid, const FString& Label, TFunction<void()> OnClick);

	/** On/off button - pressing it flips Value and changes the text to "Label: 켬" (on). Value must outlive the screen */
	UButton* AddToggleButton(UUniformGridPanel* Grid, const FString& Label, bool& Value);

	void AddResultLog(const FString& Tag, const FOneSdkPurchaseResult& Result);

private:
	UPROPERTY()
	TObjectPtr<UButton> Button_Connect;

	UPROPERTY()
	TObjectPtr<UButton> Button_QueryPurchases;

	UPROPERTY()
	TObjectPtr<UButton> Button_Disconnect;

	UPROPERTY()
	TObjectPtr<UScrollBox> ScrollBox_INAPP;

	UPROPERTY()
	TObjectPtr<UScrollBox> ScrollBox_SUBS;

	UPROPERTY()
	TObjectPtr<UTextBlock> TextBlock_Gold;

	void RebuildProductCells();
	UWidget* MakeProductCell(const FOneSdkProductDetails& Product, int32 Index);
	void UpdateButtonStates();
	void UpdateGoldDisplay(int64 Gold);
	void OnNotice(const FSampleNotice& Notice);

	/** Puts the receipt of the last purchase (OriginalJson, Signature) on the clipboard - for trying a server verification API by hand */
	void CopyReceipt();

	/** Logs the product description registered in the store (FOneSdkProductDetails::Description) for each queried product */
	void LogProductDescriptions();
};

// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Interfaces/OnlineStoreInterfaceV2.h"
#include "OssProductCellBase.generated.h"

class UTextBlock;
class UButton;
class UImage;
class UTexture2D;

DECLARE_DELEGATE_OneParam(FOnOssProductCellClicked, const FString& /*OfferId*/);

/**
 * One product in the store list. The layout comes from a Widget Blueprint subclass (/Game/UI/ProductItemCell); widgets are
 * bound by name and all of them are optional. Without a Blueprint, RebuildWidget() builds a plain default row so the class
 * also works on its own. Everything shown comes from FOnlineStoreOffer - no ONE store-specific type is involved.
 *
 * Widget names: TextBlock_Title, TextBlock_Price, Button_Buy or Button_Item (the whole cell as a button), Image_Thumbnail,
 * Badge_Owned (any widget, shown while the user owns the subscription).
 */
UCLASS()
class ONESTOREIAPOSSDEMO_API UOssProductCellBase : public UUserWidget
{
	GENERATED_BODY()

public:
	void InitializeCell(const FOnlineStoreOfferRef& InOffer);

	FOnOssProductCellClicked OnCellClicked;

	/** Fired after the offer data is applied; use the getters below to decorate the row (icons, colors). */
	UFUNCTION(BlueprintImplementableEvent, Category = "ONE store Sample")
	void OnCellInitialized();

	UFUNCTION(BlueprintPure, Category = "ONE store Sample")
	FString GetOfferId() const { return OfferId; }

	/** "inapp" / "subscription" / "auto" / "unknown". */
	UFUNCTION(BlueprintPure, Category = "ONE store Sample")
	FString GetProductType() const { return ProductType; }

	UFUNCTION(BlueprintPure, Category = "ONE store Sample")
	FText GetOfferTitle() const { return Title; }

	UFUNCTION(BlueprintPure, Category = "ONE store Sample")
	FText GetOfferPrice() const { return Price; }

	/** Sets Image_Thumbnail when the layout has one. nullptr keeps the picture of the layout. */
	UFUNCTION(BlueprintCallable, Category = "ONE store Sample")
	void SetThumbnailTexture(UTexture2D* Texture);

	/** Shows or hides Badge_Owned: the user owns this subscription. */
	UFUNCTION(BlueprintCallable, Category = "ONE store Sample")
	void SetOwned(bool bInOwned);

	UFUNCTION(BlueprintPure, Category = "ONE store Sample")
	bool IsOwned() const { return bOwned; }

protected:
	virtual void NativeConstruct() override;
	virtual TSharedRef<SWidget> RebuildWidget() override;

	/** Builds the fallback layout when the (Blueprint) widget tree is empty. */
	void BuildDefaultLayout();

	/** "1,200원", "9,900원 / 월": numeric PriceText (ONE store sends "1200") gets separators and the currency. */
	static FText FormatPrice(const FOnlineStoreOffer& Offer, bool bSubscription);

	UPROPERTY(BlueprintReadOnly, Category = "ONE store Sample", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TextBlock_Title;

	UPROPERTY(BlueprintReadOnly, Category = "ONE store Sample", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TextBlock_Price;

	UPROPERTY(BlueprintReadOnly, Category = "ONE store Sample", meta = (BindWidgetOptional))
	TObjectPtr<UButton> Button_Buy;

	/** The whole cell as a button; behaves like Button_Buy. */
	UPROPERTY(BlueprintReadOnly, Category = "ONE store Sample", meta = (BindWidgetOptional))
	TObjectPtr<UButton> Button_Item;

	UPROPERTY(BlueprintReadOnly, Category = "ONE store Sample", meta = (BindWidgetOptional))
	TObjectPtr<UImage> Image_Thumbnail;

	/** Shown while the user owns the subscription (SetOwned). */
	UPROPERTY(BlueprintReadOnly, Category = "ONE store Sample", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> Badge_Owned;

private:
	UFUNCTION()
	void HandleBuyClicked();

	void ApplyTexts();
	void ApplyOwned();

	FString OfferId;
	FString ProductType;
	FText Title;
	FText Price;
	bool bInitialized = false;
	bool bOwned = false;
};

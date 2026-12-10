// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "ONEstoreOnlineTypes.h"
#include "Interfaces/OnlineStoreInterfaceV2.h"
#include "Interfaces/OnlinePurchaseInterface.h"
#include "Interfaces/OnlineEntitlementsInterface.h"
#include "Interfaces/OnlineIdentityInterface.h"
#include "OnlineError.h"
#include "Serialization/JsonSerializerMacros.h"

/**
 * Store/receipt data and the builders that turn ONE store SDK results into FOnlineStoreOffer / FPurchaseReceipt.
 * Platform-independent, so the shapes can be unit-tested and reused off Android.
 */

/** One ProductDetail as delivered by ONEstoreStoreHelper.nativeProductDetailsResponse(). */
struct ONESTOREONLINECOMMON_API FONEstoreProductData
{
	FString ProductId;
	EONEstoreProductType Type = EONEstoreProductType::Unknown;
	FString Title;
	FString PriceText;
	int64 PriceAmountMicros = 0;
	FString CurrencyCode;
	FString OriginalJson;
};

/** One PurchaseData as delivered by the PURCHASE_ARRAYS native callbacks. */
struct ONESTOREONLINECOMMON_API FONEstoreTransactionData
{
	FString ProductId;
	EONEstoreProductType Type = EONEstoreProductType::Unknown;
	EONEstorePurchaseState PurchaseState = EONEstorePurchaseState::Unspecified;
	FString PurchaseToken;
	FString OrderId;
	bool bAcknowledged = false;
	int32 RecurringState = -1;
	int32 Quantity = 1;
	int64 PurchaseTimeMs = 0;
	FString DeveloperPayload;
	/** Base64(originalJson) exactly as signed; never re-encoded on the C++ side. */
	FString OriginalJsonBase64;
	FString Signature;

	bool IsValid() const { return !PurchaseToken.IsEmpty() && !ProductId.IsEmpty(); }
	FString ToDebugString() const;
};

/** Arguments for ONEstoreStoreHelper.launchPurchaseFlow(). */
struct ONESTOREONLINECOMMON_API FONEstorePurchaseFlowParams
{
	FString ProductId;
	EONEstoreProductType TypeHint = EONEstoreProductType::Unknown;
	int32 Quantity = 1;
	FString DeveloperPayload;
	FString ProductName;
	FString GameUserId;
	bool bPromotionApplicable = false;
	FString OldPurchaseToken;
	int32 ProrationMode = 0;
};

/**
 * JSON stored in FPurchaseReceipt::FLineItemInfo::ValidationInfo for PURCHASED transactions.
 * FinalizePurchase() reads productType from it; servers read purchaseData + signature.
 */
class ONESTOREONLINECOMMON_API FONEstoreReceiptValidationInfo : public FJsonSerializable
{
public:
	FString Store = TEXT("ONEstore");
	FString ProductType;
	FString ProductId;
	FString PurchaseToken;
	FString OrderId;
	bool bIsAcknowledged = false;
	FString PurchaseData;
	FString Signature;
	FString StoreCode;

	BEGIN_JSON_SERIALIZER
		JSON_SERIALIZE("store", Store);
		JSON_SERIALIZE("productType", ProductType);
		JSON_SERIALIZE("productId", ProductId);
		JSON_SERIALIZE("purchaseToken", PurchaseToken);
		JSON_SERIALIZE("orderId", OrderId);
		JSON_SERIALIZE("isAcknowledged", bIsAcknowledged);
		JSON_SERIALIZE("purchaseData", PurchaseData);
		JSON_SERIALIZE("signature", Signature);
		JSON_SERIALIZE("storeCode", StoreCode);
	END_JSON_SERIALIZER

	static FONEstoreReceiptValidationInfo FromTransaction(const FONEstoreTransactionData& Transaction, const FString& InStoreCode);
	static bool TryParse(const FString& Json, FONEstoreReceiptValidationInfo& OutInfo);
};

/** The app license as an entitlement. GetAttribute() exposes what FOnlineEntitlement has no field for. */
class ONESTOREONLINECOMMON_API FONEstoreAppLicenseEntitlement : public FOnlineEntitlement
{
public:
	explicit FONEstoreAppLicenseEntitlement(const FONEstoreAppLicense& InLicense);

	virtual bool GetAttribute(const FString& AttrName, FString& OutAttrValue) const override;

	FONEstoreAppLicense License;
};

namespace ONEstore
{
	/** Map (IapResult code, purchaseState) onto the engine's transaction state. */
	ONESTOREONLINECOMMON_API EPurchaseTransactionState ToTransactionState(int32 Code, EONEstorePurchaseState PurchaseState);

	/**
	 * FOnlineError for a checkout result. ErrorCode is one of the strings the engine's
	 * PurchaseStatusFromOnlineError() matches; ErrorRaw is "onestore.<code>".
	 */
	ONESTOREONLINECOMMON_API FOnlineError MakePurchaseError(EPurchaseTransactionState State, int32 Code, const FString& Message);

	/** FOnlineError for non-checkout operations (bSucceeded == (Code == 0)). */
	ONESTOREONLINECOMMON_API FOnlineError MakeError(int32 Code, const FString& Message);

	ONESTOREONLINECOMMON_API const TCHAR* LexToString(EPurchaseTransactionState State);

	/** ProductDetail -> FOnlineStoreOffer (NumericPrice in the currency's minor units, DynamicFields ProductType/PriceAmountMicros/OriginalJson). */
	ONESTOREONLINECOMMON_API TSharedRef<FOnlineStoreOffer> BuildOffer(const FONEstoreProductData& Product);

	/** Product type recorded in an offer's DynamicFields, Unknown when absent. */
	ONESTOREONLINECOMMON_API EONEstoreProductType GetOfferProductType(const FOnlineStoreOffer& Offer);

	/** ValidationInfo JSON for a PURCHASED transaction. */
	ONESTOREONLINECOMMON_API FString BuildValidationInfo(const FONEstoreTransactionData& Data, const FString& StoreCode);

	/** Receipt for a store transaction: TransactionId == LineItem.UniqueId == purchaseToken; ValidationInfo only when Purchased. */
	ONESTOREONLINECOMMON_API TSharedRef<FPurchaseReceipt> BuildReceipt(const FONEstoreTransactionData& Data, EPurchaseTransactionState State, const FString& StoreCode);

	/** App license -> FOnlineEntitlement: Id "app-license", ItemId = package name, Namespace "onestore", Status "granted". */
	ONESTOREONLINECOMMON_API TSharedRef<FOnlineEntitlement> BuildAppLicenseEntitlement(const FONEstoreAppLicense& License);

	/** IOnlineIdentity::GetUserPrivilege(CanPlay) result bits for a license outcome: NoFailures only when granted. */
	ONESTOREONLINECOMMON_API uint32 PrivilegeResultsFromLicense(const FONEstoreAppLicense& License);

	/** Receipt echoing the requested offers (failed / rejected checkouts). Always one offer with one line item. */
	ONESTOREONLINECOMMON_API TSharedRef<FPurchaseReceipt> BuildRequestReceipt(const FPurchaseCheckoutRequest& Request, EPurchaseTransactionState State, const FString& TransactionId);
}

// Copyright One store Co., Ltd.

#include "ONEstoreCommerceTypes.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/Culture.h"
#include "Internationalization/FastDecimalFormat.h"

#define LOCTEXT_NAMESPACE "OnlineSubsystemONEstore"

FString FONEstoreTransactionData::ToDebugString() const
{
	return FString::Printf(TEXT("ProductId=%s Type=%s State=%d Token=%s OrderId=%s Acked=%d Qty=%d Recurring=%d"),
		*ProductId,
		ONEstore::ProductTypeToString(Type),
		static_cast<int32>(PurchaseState),
		*PurchaseToken,
		*OrderId,
		bAcknowledged ? 1 : 0,
		Quantity,
		RecurringState);
}

FONEstoreReceiptValidationInfo FONEstoreReceiptValidationInfo::FromTransaction(const FONEstoreTransactionData& Transaction, const FString& InStoreCode)
{
	FONEstoreReceiptValidationInfo Info;
	Info.ProductType = ONEstore::ProductTypeToString(Transaction.Type);
	Info.ProductId = Transaction.ProductId;
	Info.PurchaseToken = Transaction.PurchaseToken;
	Info.OrderId = Transaction.OrderId;
	Info.bIsAcknowledged = Transaction.bAcknowledged;
	Info.PurchaseData = Transaction.OriginalJsonBase64;
	Info.Signature = Transaction.Signature;
	Info.StoreCode = InStoreCode;
	return Info;
}

bool FONEstoreReceiptValidationInfo::TryParse(const FString& Json, FONEstoreReceiptValidationInfo& OutInfo)
{
	if (Json.IsEmpty())
	{
		return false;
	}
	return OutInfo.FromJson(Json);
}

namespace ONEstore
{
	EPurchaseTransactionState ToTransactionState(int32 Code, EONEstorePurchaseState PurchaseState)
	{
		switch (static_cast<EONEstoreResponseCode>(Code))
		{
		case EONEstoreResponseCode::Ok:
			// Only a completed purchase is a purchase. A canceled or refunded one, or a result with no purchase data, is not a valid purchase.
			return PurchaseState == EONEstorePurchaseState::Purchased ? EPurchaseTransactionState::Purchased : EPurchaseTransactionState::Invalid;
		case EONEstoreResponseCode::UserCanceled:
			return EPurchaseTransactionState::Canceled;
		case EONEstoreResponseCode::ItemAlreadyOwned:
		case EONEstoreResponseCode::ItemNotOwned:
			return EPurchaseTransactionState::Invalid;
		case EONEstoreResponseCode::NeedLogin:
		case EONEstoreResponseCode::NeedUpdate:
		case EONEstoreResponseCode::SecurityError:
		case EONEstoreResponseCode::BlockedApp:
			return EPurchaseTransactionState::NotAllowed;
		default:
			return EPurchaseTransactionState::Failed;
		}
	}

	FOnlineError MakePurchaseError(EPurchaseTransactionState State, int32 Code, const FString& Message)
	{
		if (State == EPurchaseTransactionState::Purchased)
		{
			return FOnlineError(true);
		}

		const TCHAR* ErrorCode = EngineErrorCodes::Failure;
		FText DefaultMessage;
		switch (State)
		{
		case EPurchaseTransactionState::Canceled:
			ErrorCode = EngineErrorCodes::UserCancelled;
			DefaultMessage = LOCTEXT("TransactionCanceled", "Transaction Canceled");
			break;
		case EPurchaseTransactionState::Deferred:
			ErrorCode = EngineErrorCodes::Deferred;
			DefaultMessage = LOCTEXT("TransactionDeferred", "Transaction Deferred");
			break;
		case EPurchaseTransactionState::Invalid:
			ErrorCode = EngineErrorCodes::Invalid;
			DefaultMessage = LOCTEXT("TransactionInvalid", "Invalid purchase result");
			break;
		case EPurchaseTransactionState::Failed:
		case EPurchaseTransactionState::NotAllowed:
			ErrorCode = EngineErrorCodes::Failure;
			DefaultMessage = LOCTEXT("TransactionFailed", "Transaction Failed");
			break;
		default:
			ErrorCode = EngineErrorCodes::UnexpectedState;
			DefaultMessage = LOCTEXT("TransactionUnexpected", "Unexpected purchase result");
			break;
		}

		FOnlineError Error(false);
		Error.SetFromErrorCode(FString(ErrorCode));
		Error.ErrorRaw = MakeErrorRaw(Code);
		Error.ErrorMessage = Message.IsEmpty()
			? FText::Format(LOCTEXT("TransactionMessageFmt", "{0} ({1})"), DefaultMessage, FText::FromString(DescribeResponseCode(Code)))
			: FText::FromString(Message);
		return Error;
	}

	FOnlineError MakeError(int32 Code, const FString& Message)
	{
		if (IsSuccess(Code))
		{
			return FOnlineError(true);
		}
		FOnlineError Error(false);
		Error.SetFromErrorCode(MakeErrorRaw(Code));
		Error.ErrorRaw = MakeErrorRaw(Code);
		Error.ErrorMessage = Message.IsEmpty() ? FText::FromString(DescribeResponseCode(Code)) : FText::FromString(Message);
		return Error;
	}

	const TCHAR* LexToString(EPurchaseTransactionState State)
	{
		switch (State)
		{
		case EPurchaseTransactionState::NotStarted: return TEXT("NotStarted");
		case EPurchaseTransactionState::Processing: return TEXT("Processing");
		case EPurchaseTransactionState::Purchased:  return TEXT("Purchased");
		case EPurchaseTransactionState::Failed:     return TEXT("Failed");
		case EPurchaseTransactionState::Deferred:   return TEXT("Deferred");
		case EPurchaseTransactionState::Canceled:   return TEXT("Canceled");
		case EPurchaseTransactionState::Restored:   return TEXT("Restored");
		case EPurchaseTransactionState::NotAllowed: return TEXT("NotAllowed");
		case EPurchaseTransactionState::Invalid:    return TEXT("Invalid");
		default:                                    return TEXT("Unknown");
		}
	}

	TSharedRef<FOnlineStoreOffer> BuildOffer(const FONEstoreProductData& Product)
	{
		TSharedRef<FOnlineStoreOffer> Offer = MakeShared<FOnlineStoreOffer>();
		Offer->OfferId = Product.ProductId;
		Offer->Title = FText::FromString(Product.Title);
		Offer->PriceText = FText::FromString(Product.PriceText);
		Offer->RegularPriceText = Offer->PriceText;
		Offer->CurrencyCode = Product.CurrencyCode;
		Offer->ReleaseDate = FDateTime::MinValue();
		Offer->ExpirationDate = FDateTime::MaxValue();

		// priceAmountMicros -> minor units of the currency (KRW has 0 fractional digits, so 1,100 KRW -> 1100).
		FInternationalization& I18N = FInternationalization::Get();
		const FCultureRef Culture = I18N.GetCurrentCulture();
		const FDecimalNumberFormattingRules& FormattingRules = Culture->GetCurrencyFormattingRules(Product.CurrencyCode);
		const int32 FractionalDigits = FormattingRules.CultureDefaultFormattingOptions.MaximumFractionalDigits;
		const double Scaled = static_cast<double>(Product.PriceAmountMicros) * FMath::Pow(10.0, static_cast<double>(FractionalDigits - 6));
		Offer->NumericPrice = static_cast<int64>(FMath::TruncToDouble(Scaled + 0.5));
		Offer->RegularPrice = Offer->NumericPrice;

		Offer->DynamicFields.Add(Keys::ProductType, ProductTypeToString(Product.Type));
		Offer->DynamicFields.Add(Keys::PriceAmountMicros, ::LexToString(Product.PriceAmountMicros));
		Offer->DynamicFields.Add(Keys::OriginalJson, Product.OriginalJson);
		return Offer;
	}

	EONEstoreProductType GetOfferProductType(const FOnlineStoreOffer& Offer)
	{
		if (const FString* Type = Offer.DynamicFields.Find(Keys::ProductType))
		{
			return ProductTypeFromString(*Type);
		}
		return EONEstoreProductType::Unknown;
	}

	FString BuildValidationInfo(const FONEstoreTransactionData& Data, const FString& StoreCode)
	{
		return FONEstoreReceiptValidationInfo::FromTransaction(Data, StoreCode).ToJson(false);
	}

	TSharedRef<FPurchaseReceipt> BuildReceipt(const FONEstoreTransactionData& Data, EPurchaseTransactionState State, const FString& StoreCode)
	{
		TSharedRef<FPurchaseReceipt> Receipt = MakeShared<FPurchaseReceipt>();
		Receipt->TransactionId = Data.PurchaseToken;
		Receipt->TransactionState = State;

		FPurchaseReceipt::FReceiptOfferEntry Entry(FString(), Data.ProductId, FMath::Max(1, Data.Quantity));
		FPurchaseReceipt::FLineItemInfo& LineItem = Entry.LineItems.Emplace_GetRef();
		LineItem.ItemName = Data.ProductId;
		LineItem.UniqueId = Data.PurchaseToken;
		// Only a purchased receipt carries ValidationInfo, so FLineItemInfo::IsRedeemable() is false for any other state.
		if (State == EPurchaseTransactionState::Purchased)
		{
			LineItem.ValidationInfo = BuildValidationInfo(Data, StoreCode);
		}
		Receipt->AddReceiptOffer(MoveTemp(Entry));
		return Receipt;
	}

	TSharedRef<FPurchaseReceipt> BuildRequestReceipt(const FPurchaseCheckoutRequest& Request, EPurchaseTransactionState State, const FString& TransactionId)
	{
		TSharedRef<FPurchaseReceipt> Receipt = MakeShared<FPurchaseReceipt>();
		Receipt->TransactionId = TransactionId;
		Receipt->TransactionState = State;
		// Always one offer with one line item: the engine's checkout proxy indexes [0][0] without checking.
		for (const FPurchaseCheckoutRequest::FPurchaseOfferEntry& Offer : Request.PurchaseOffers)
		{
			FPurchaseReceipt::FReceiptOfferEntry Entry(Offer.OfferNamespace, Offer.OfferId, FMath::Max(1, Offer.Quantity));
			FPurchaseReceipt::FLineItemInfo& LineItem = Entry.LineItems.Emplace_GetRef();
			LineItem.ItemName = Offer.OfferId;
			LineItem.UniqueId = TransactionId;
			Receipt->AddReceiptOffer(MoveTemp(Entry));
		}
		if (Receipt->ReceiptOffers.IsEmpty())
		{
			FPurchaseReceipt::FReceiptOfferEntry Entry(FString(), FString(), 1);
			Entry.LineItems.Emplace_GetRef().UniqueId = TransactionId;
			Receipt->AddReceiptOffer(MoveTemp(Entry));
		}
		return Receipt;
	}
}

// ---------------------------------------------------------------- app license

FONEstoreAppLicenseEntitlement::FONEstoreAppLicenseEntitlement(const FONEstoreAppLicense& InLicense)
	: License(InLicense)
{
	Id = ONEstore::License::EntitlementId;
	Name = TEXT("ONE store app license");
	ItemId = InLicense.PackageName;
	Namespace = ONEstore::License::Namespace;
	bIsConsumable = false;
	RemainingCount = 1;
	ConsumedCount = 0;
	StartDate = InLicense.CheckedAt.ToIso8601();
	Status = InLicense.IsGranted() ? ONEstore::License::StatusGranted : TEXT("denied");
}

bool FONEstoreAppLicenseEntitlement::GetAttribute(const FString& AttrName, FString& OutAttrValue) const
{
	if (AttrName == ONEstore::License::AttrLicense)   { OutAttrValue = License.License; return true; }
	if (AttrName == ONEstore::License::AttrSignature) { OutAttrValue = License.Signature; return true; }
	if (AttrName == ONEstore::License::AttrStrict)    { OutAttrValue = License.bStrict ? TEXT("true") : TEXT("false"); return true; }
	if (AttrName == ONEstore::License::AttrCheckedAt) { OutAttrValue = License.CheckedAt.ToIso8601(); return true; }
	return false;
}

namespace ONEstore
{
	TSharedRef<FOnlineEntitlement> BuildAppLicenseEntitlement(const FONEstoreAppLicense& License)
	{
		return MakeShared<FONEstoreAppLicenseEntitlement>(License);
	}

	uint32 PrivilegeResultsFromLicense(const FONEstoreAppLicense& License)
	{
		using EPrivilegeResults = IOnlineIdentity::EPrivilegeResults;
		switch (License.Status)
		{
		case EONEstoreLicenseStatus::Granted:
			return static_cast<uint32>(EPrivilegeResults::NoFailures);
		case EONEstoreLicenseStatus::Error:
			if (License.ErrorCode == static_cast<int32>(EONEstoreResponseCode::PluginLicenseTimeout)
				|| License.ErrorCode == static_cast<int32>(EONEstoreResponseCode::ServiceUnavailable))
			{
				return static_cast<uint32>(EPrivilegeResults::GenericFailure) | static_cast<uint32>(EPrivilegeResults::NetworkConnectionUnavailable);
			}
			return static_cast<uint32>(EPrivilegeResults::GenericFailure);
		default:
			// Denied, or never checked: not licensed until proven otherwise.
			return static_cast<uint32>(EPrivilegeResults::GenericFailure);
		}
	}
}

#undef LOCTEXT_NAMESPACE

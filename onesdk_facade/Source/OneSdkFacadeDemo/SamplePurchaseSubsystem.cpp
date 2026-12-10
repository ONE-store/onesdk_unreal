// Copyright One store Co., Ltd.

#include "SamplePurchaseSubsystem.h"
#include "AppStoreExtensions.h"
#include "IAPSaveGame.h"
#include "OneSdkFacadeDemo.h"
#include "OneStoreExtensions.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/DateTime.h"

namespace
{
	const FString SaveSlot = TEXT("ONEstoreIAPSave");
	constexpr int32 MaxLogHistory = 300;
	constexpr int32 MaxGrantedTokens = 200;

	// Sample values - a real game derives them from the account (Google Play: obfuscated account and profile IDs, ONE store: game user ID for promotions,
	// App Store: a UUID made per account)
	const TCHAR* const SampleAccountId = TEXT("sample-account-0001");
	const TCHAR* const SampleProfileId = TEXT("sample-profile-01");
	const TCHAR* const SampleGameUserId = TEXT("sample-user-0001");
	const TCHAR* const SampleAppAccountToken = TEXT("5A0E1F2C-3B4D-4C5E-8F60-718293A4B5C6");

	FString TypeName(EOneSdkProductType Type)
	{
		switch (Type)
		{
		case EOneSdkProductType::InApp: return TEXT("INAPP");
		case EOneSdkProductType::Subs:  return TEXT("SUBS");
		default:                        return TEXT("AUTO");
		}
	}

	/** What the user should do differs by status - false for a status that needs no notice */
	bool MakeNotice(const FOneSdkPurchaseResult& Result, FSampleNotice& Out)
	{
		switch (Result.Status)
		{
		case EOneSdkPurchaseStatus::Ok:
		case EOneSdkPurchaseStatus::UserCanceled:        // The user closed it - do nothing
		case EOneSdkPurchaseStatus::PurchaseInProgress:  // Wait for the result of the first purchase
		case EOneSdkPurchaseStatus::ItemAlreadyOwned:    // Handled quietly by restoring purchases
			return false;

		case EOneSdkPurchaseStatus::ItemUnavailable:
			Out.Message = TEXT("지금은 판매하지 않는 상품입니다.");
			break;
		case EOneSdkPurchaseStatus::ItemNotOwned:
			Out.Message = TEXT("보유하지 않은 상품입니다. 구매 내역을 다시 확인합니다.");
			break;
		case EOneSdkPurchaseStatus::PurchaseNotAllowed:
			Out.Message = TEXT("이 앱에서는 결제할 수 없습니다. 고객센터에 아래 오류 코드를 알려 주세요.");
			break;
		case EOneSdkPurchaseStatus::FeatureNotSupported:
			Out.Message = TEXT("이 스토어에서 지원하지 않는 기능입니다.");
			break;
		case EOneSdkPurchaseStatus::PaymentFailed:
			Out.Message = TEXT("결제 수단에 문제가 있습니다. 결제 수단을 확인한 뒤 다시 시도해 주세요.");
			break;
		case EOneSdkPurchaseStatus::StoreActionRequired:
			Out.Message = TEXT("스토어 앱에서 로그인 · 설치 · 업데이트가 필요합니다. 스토어 앱을 확인한 뒤 다시 시도해 주세요.");
			break;
		case EOneSdkPurchaseStatus::ServiceUnavailable:
			Out.Message = TEXT("스토어에 연결할 수 없습니다. 잠시 후 다시 시도해 주세요.");
			break;
		case EOneSdkPurchaseStatus::SignatureInvalid:
			Out.Message = TEXT("구매 정보를 확인할 수 없어 지급하지 않았습니다.");
			break;
		case EOneSdkPurchaseStatus::DeveloperError:
		case EOneSdkPurchaseStatus::ModuleNotInstalled:
		case EOneSdkPurchaseStatus::NotInitialized:
			Out.Message = TEXT("결제 연동 설정에 문제가 있습니다(개발자 확인 필요).");
			break;
		default:
			Out.Message = TEXT("결제를 완료하지 못했습니다. 잠시 후 다시 시도해 주세요.");
			break;
		}
		Out.Title = TEXT("결제 안내");
		Out.ErrorCode = Result.ErrorCode;
		return true;
	}
}

USamplePurchaseSubsystem* USamplePurchaseSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<USamplePurchaseSubsystem>() : nullptr;
}

// ──────────────────────────────────────────────
// Lifetime
// ──────────────────────────────────────────────

void USamplePurchaseSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	ProductTable = LoadObject<UDataTable>(nullptr, TEXT("/Game/IAP/DT_Products.DT_Products"));
	if (ProductTable && ProductTable->GetRowStruct() != FSampleProductRow::StaticStruct())
	{
		ProductTable = nullptr;
	}

	if (UGameplayStatics::DoesSaveGameExist(SaveSlot, 0))
	{
		SaveData = Cast<UIAPSaveGame>(UGameplayStatics::LoadGameFromSlot(SaveSlot, 0));
	}
	if (!SaveData)
	{
		SaveData = NewObject<UIAPSaveGame>(this);
	}
}

void USamplePurchaseSubsystem::Deinitialize()
{
	UOneSdkPurchase::OnPurchasesUpdated().Remove(PurchasesUpdatedHandle);
	if (Store == EOneSdkStore::AppStore)
	{
		UAppStoreExtensions::SetPromotedPurchaseHandler(FAppStorePromotedPurchaseHandler());
	}
	if (bConnected)
	{
		// At app exit - purchases are not used any more
		UOneSdkPurchase::Disconnect();
	}
	Super::Deinitialize();
}

void USamplePurchaseSubsystem::Start()
{
	if (bStarted)
	{
		return;
	}
	bStarted = true;

	// Once before the first purchase request - the ONE store public key comes from the project settings (OneSdk.initialize runs here too).
	// The Google Play public key is not in the project settings: when given, signatures are verified on the device (usually done on the server).
	FOneSdkPurchaseConfig Config;
	GConfig->GetString(TEXT("OneSdkFacadeDemo"), TEXT("GooglePlayPublicKey"), Config.GooglePlayPublicKey, GGameIni);
	UOneSdkPurchase::Configure(Config);

	// Purchases completed outside the app (promotions, completed pending payments and so on) - received even when the shop screen is closed
	PurchasesUpdatedHandle = UOneSdkPurchase::OnPurchasesUpdated().AddUObject(this, &USamplePurchaseSubsystem::OnPurchasesUpdated);

	Store = UOneSdkPurchase::GetActiveStore();

	FString Included;
	if (UOneSdkPurchase::IsOneStoreIncluded()) Included += TEXT("ONE store ");
	if (UOneSdkPurchase::IsGooglePlayIncluded()) Included += TEXT("Google Play ");
	if (UOneSdkPurchase::IsAppStoreIncluded()) Included += TEXT("App Store ");
	Log(FString::Printf(TEXT("[Build] Stores in this build: %s"), Included.IsEmpty() ? TEXT("none") : *Included));
	Log(FString::Printf(TEXT("[Build] Active store (ONEsdk adapter): %s"), *UEnum::GetValueAsString(Store)));
	if (UOneSdkPurchase::IsGooglePlayIncluded() && !UOneSdkPurchase::IsOneStoreIncluded())
	{
		Log(FString::Printf(TEXT("[Build] Google Play signature check on the device: %s"),
			Config.GooglePlayPublicKey.IsEmpty() ? TEXT("off (no GooglePlayPublicKey in DefaultGame.ini)") : TEXT("on")));
	}
	if (!ProductTable)
	{
		Log(TEXT("[Warning] Product table not found or not FSampleProductRow (/Game/IAP/DT_Products)."));
	}

	// App Store promoted purchase - the user pressed an in-app product on the app's App Store page and the app opened. The store only hands over the product; the app has to make the purchase.
	// Register once at app start: products that arrived before the registration are handed over then (iOS 16.4 or later)
	if (Store == EOneSdkStore::AppStore)
	{
		Log(FString::Printf(TEXT("[Build] App Store: can make payments: %s, promoted purchases supported: %s"),
			UAppStoreExtensions::CanMakePayments() ? TEXT("yes") : TEXT("no"),
			UAppStoreExtensions::IsPromotedPurchaseSupported() ? TEXT("yes") : TEXT("no")));
		UAppStoreExtensions::SetPromotedPurchaseHandler(FAppStorePromotedPurchaseHandler::CreateUObject(this, &USamplePurchaseSubsystem::OnPromotedPurchase));
	}

	if (Store != EOneSdkStore::None)
	{
		Connect();
	}
}

void USamplePurchaseSubsystem::OnPromotedPurchase(const FOneSdkProductDetails& Product)
{
	// A real game keeps the product while loading or in a tutorial and calls Purchase when it can show the purchase screen. The sample buys right away
	Log(FString::Printf(TEXT("[PromotedPurchase] %s picked on the App Store - starting the purchase."), *Product.ProductId));
	Purchase(Product);
}

// ──────────────────────────────────────────────
// Connect → Products
// ──────────────────────────────────────────────

void USamplePurchaseSubsystem::Connect()
{
	if (bConnected)
	{
		Log(TEXT("[Connect] Already connected."));
		return;
	}
	if (bConnecting)
	{
		return;
	}

	bConnecting = true;
	OnStateChanged.Broadcast();
	Log(TEXT("[Connect] Connecting to the store..."));
	UOneSdkPurchase::Connect(FOneSdkPurchaseCallback::CreateUObject(this, &USamplePurchaseSubsystem::OnConnected));
}

void USamplePurchaseSubsystem::OnConnected(const FOneSdkPurchaseResult& Result)
{
	bConnecting = false;

	if (Result.IsOk())
	{
		bConnected = true;
		Log(FString::Printf(TEXT("[Connect] Connected. Store: %s"), *Result.Store));

		RefreshProducts();
		// An unconfirmed purchase is refunded or comes again - find and process them on connect
		RestorePurchases();
	}
	else if (Result.Status == EOneSdkPurchaseStatus::StoreActionRequired)
	{
		LogResult(TEXT("[Connect]"), Result);
		ResolveStoreAction(Result, [this]() { Connect(); });
	}
	else
	{
		LogResult(TEXT("[Connect]"), Result);
		Notify(Result);
	}

	OnStateChanged.Broadcast();
}

void USamplePurchaseSubsystem::Disconnect()
{
	Log(TEXT("[Disconnect] Unbinding - requests in progress end with ServiceUnavailable. The next request reconnects."));
	UOneSdkPurchase::Disconnect();
	bConnected = false;
	bConnecting = false;
	OnStateChanged.Broadcast();
}

void USamplePurchaseSubsystem::RefreshProducts()
{
	if (PendingProductQueries > 0)
	{
		return;
	}
	IncomingProducts.Reset();

	// The product table as ID lists per type - one product query per type
	TMap<EOneSdkProductType, TArray<FString>> IdsByType;
	for (const FSampleProductRow* Row : GetProductRows())
	{
		const FString& ProductId = Row->GetProductId(Store);
		if (!ProductId.IsEmpty())
		{
			IdsByType.FindOrAdd(Row->Type).AddUnique(ProductId);
		}
	}
	if (IdsByType.IsEmpty())
	{
		Log(TEXT("[QueryProducts] No products in the product table (/Game/IAP/DT_Products)."));
		return;
	}

	FString Counts;
	for (const TPair<EOneSdkProductType, TArray<FString>>& Query : IdsByType)
	{
		Counts += FString::Printf(TEXT("%s%s: %d"), Counts.IsEmpty() ? TEXT("") : TEXT(", "), *TypeName(Query.Key), Query.Value.Num());
	}
	Log(FString::Printf(TEXT("[QueryProducts] Querying products (%s)..."), *Counts));

	PendingProductQueries = IdsByType.Num();
	OnStateChanged.Broadcast();
	for (const TPair<EOneSdkProductType, TArray<FString>>& Query : IdsByType)
	{
		UOneSdkPurchase::QueryProductDetails(Query.Value, Query.Key,
			FOneSdkProductDetailsCallback::CreateUObject(this, &USamplePurchaseSubsystem::OnProductDetails));
	}
}

void USamplePurchaseSubsystem::OnProductDetails(const FOneSdkProductDetailsResult& Result)
{
	if (Result.IsOk())
	{
		IncomingProducts.Append(Result.ProductDetails);
		Log(FString::Printf(TEXT("[QueryProducts] %d item(s) received."), Result.ProductDetails.Num()));
	}
	else
	{
		Log(FString::Printf(TEXT("[QueryProducts] Failed - %s (%s) %s%s"), *UEnum::GetValueAsString(Result.Status), *Result.ErrorCode,
			*Result.Message, Result.Hint.IsEmpty() ? TEXT("") : *(TEXT("\n  hint: ") + Result.Hint)));
	}

	if (--PendingProductQueries > 0)
	{
		return;
	}

	// In product table order - the order the store returns is not defined
	TArray<FString> Order;
	for (const FSampleProductRow* Row : GetProductRows())
	{
		Order.Add(Row->GetProductId(Store));
	}
	IncomingProducts.StableSort([&Order](const FOneSdkProductDetails& A, const FOneSdkProductDetails& B)
	{
		return Order.IndexOfByKey(A.ProductId) < Order.IndexOfByKey(B.ProductId);
	});
	Products = MoveTemp(IncomingProducts);
	IncomingProducts.Reset();

	OnProductsChanged.Broadcast();
	OnStateChanged.Broadcast();
}

// ──────────────────────────────────────────────
// Purchase
// ──────────────────────────────────────────────

void USamplePurchaseSubsystem::Purchase(const FOneSdkProductDetails& Product)
{
	FOneSdkPurchaseParams Params;
	Params.Product = Product;
	Params.Quantity = Product.Type == EOneSdkProductType::InApp ? FMath::Max(1, Options.Quantity) : 1;

	FString Extra;
	if (Params.Quantity > 1)
	{
		Extra += FString::Printf(TEXT(", Quantity: %d"), Params.Quantity);
	}

	// Subscription change - replaces another owned subscription with this product
	if (Options.bReplaceSubscription && Product.Type == EOneSdkProductType::Subs)
	{
		const FOneSdkPurchaseData* Old = nullptr;
		for (const TPair<FString, FOneSdkPurchaseData>& Pair : Owned)
		{
			if (Pair.Value.ProductType == EOneSdkProductType::Subs && Pair.Key != Product.ProductId)
			{
				Old = &Pair.Value;
				break;
			}
		}
		if (Old)
		{
			Params.bSubscriptionUpdate = true;
			Params.OldPurchase = *Old;
			Params.ReplacementMode = Options.ReplacementMode;
			Extra += FString::Printf(TEXT(", Replaces: %s (%s)"), *Old->ProductId, *UEnum::GetValueAsString(Options.ReplacementMode));
		}
		else
		{
			Log(TEXT("[Purchase] Subscription replacement is on but no other subscription is owned - buying as a new one."));
		}
	}

	// Store-specific options - ONEsdk ignores the options of other stores (warning log). Fill only those of the store in use
	if (Store == EOneSdkStore::OneStore)
	{
		// Returned unchanged in the receipt - matched with the order in server verification
		Params.OneStoreOptions.DeveloperPayload = FString::Printf(TEXT("sample-%lld"), FDateTime::UtcNow().ToUnixTimestamp());
		if (Options.bOverrideProductName)
		{
			Params.OneStoreOptions.ProductName = Product.Title + TEXT(" (샘플 표시명)");
			Extra += TEXT(", ProductName: on");
		}
		if (Options.bApplyPromotion)
		{
			Params.OneStoreOptions.bApplyPromotion = true;
			Params.OneStoreOptions.PromotionGameUserId = SampleGameUserId;
			Extra += TEXT(", Promotion: on");
		}
	}
	else if (Store == EOneSdkStore::GooglePlay)
	{
		// Account identifiers - Play uses them for fraud prevention, and after a restart they tell which account an unprocessed purchase belongs to
		Params.GooglePlayOptions.ObfuscatedAccountId = SampleAccountId;
		Params.GooglePlayOptions.ObfuscatedProfileId = SampleProfileId;
		Params.GooglePlayOptions.bOfferPersonalized = Options.bOfferPersonalized;
		// The base plan, offer and purchase option IDs are the values registered in Play Console - written in the product table
		if (const FSampleProductRow* Row = FindRow(Product.ProductId))
		{
			if (Product.Type == EOneSdkProductType::Subs)
			{
				Params.GooglePlayOptions.BasePlanId = Row->GooglePlayBasePlanId;
			}
			else
			{
				Params.GooglePlayOptions.PurchaseOptionId = Row->GooglePlayPurchaseOptionId;
			}
			Params.GooglePlayOptions.OfferId = Row->GooglePlayOfferId;
		}
		if (!Params.GooglePlayOptions.BasePlanId.IsEmpty()) Extra += TEXT(", BasePlan: ") + Params.GooglePlayOptions.BasePlanId;
		if (!Params.GooglePlayOptions.PurchaseOptionId.IsEmpty()) Extra += TEXT(", PurchaseOption: ") + Params.GooglePlayOptions.PurchaseOptionId;
		if (!Params.GooglePlayOptions.OfferId.IsEmpty()) Extra += TEXT(", Offer: ") + Params.GooglePlayOptions.OfferId;
		if (Options.bOfferPersonalized) Extra += TEXT(", Personalized: on");
	}
	else if (Store == EOneSdkStore::AppStore)
	{
		// Account identifier (UUID) - comes back in the transaction unchanged (UAppStoreExtensions::AppAccountToken). Matched with the account in server verification
		Params.AppStoreOptions.AppAccountToken = SampleAppAccountToken;
		if (Options.bSimulateAskToBuy)
		{
			Params.AppStoreOptions.bSimulatesAskToBuyInSandbox = true;
			Extra += TEXT(", AskToBuy: on");
		}
	}

	Log(FString::Printf(TEXT("[Purchase] Launching purchase (ProductId: %s, Type: %s%s)"), *Product.ProductId, *TypeName(Product.Type), *Extra));

	// The button does not have to be disabled - pressing again during a purchase returns PurchaseInProgress
	UOneSdkPurchase::Purchase(Params, FOneSdkPurchaseCallback::CreateUObject(this, &USamplePurchaseSubsystem::OnPurchaseResult, Product));
}

void USamplePurchaseSubsystem::OnPurchaseResult(const FOneSdkPurchaseResult& Result, FOneSdkProductDetails Product)
{
	switch (Result.Status)
	{
	case EOneSdkPurchaseStatus::Ok:
		Log(FString::Printf(TEXT("[Purchase] Success - ProductId: %s, OrderId: %s, State: %s, Quantity: %d"),
			*Result.Purchase.ProductId, *Result.Purchase.OrderId, *UEnum::GetValueAsString(Result.Purchase.State), Result.Purchase.Quantity));
		if (Result.Purchase.IsValid())
		{
			HandlePurchases({ Result.Purchase });
		}
		break;

	case EOneSdkPurchaseStatus::UserCanceled:
		Log(TEXT("[Purchase] Canceled by the user."));
		break;

	case EOneSdkPurchaseStatus::PurchaseInProgress:
		// Pressed twice - wait for the result of the first purchase (no error screen)
		Log(TEXT("[Purchase] Another purchase is in progress - waiting for it."));
		break;

	case EOneSdkPurchaseStatus::StoreActionRequired:
		LogResult(TEXT("[Purchase]"), Result);
		ResolveStoreAction(Result, [this, Product]() { Purchase(Product); });
		break;

	case EOneSdkPurchaseStatus::ItemAlreadyOwned:
		// An unconfirmed purchase is left - find it, grant and confirm
		LogResult(TEXT("[Purchase]"), Result);
		RestorePurchases();
		break;

	default:
		// The user sees the error code ("ONESTORE-12") - support inquiries quote it as is
		LogResult(TEXT("[Purchase]"), Result);
		Notify(Result);
		break;
	}
}

// ──────────────────────────────────────────────
// Grant · Confirm
// ──────────────────────────────────────────────

void USamplePurchaseSubsystem::RestorePurchases()
{
	if (PendingPurchaseQueries > 0)
	{
		Log(TEXT("[QueryPurchases] Already querying."));
		return;
	}
	const TArray<EOneSdkProductType> Types = GetPurchaseTypes();
	Log(FString::Printf(TEXT("[QueryPurchases] Querying purchases (%d type(s))..."), Types.Num()));

	// Query per type - on the Android stores this is "restore purchases".
	// On the App Store, the 구매 복원 (restore purchases) button calls UAppStoreExtensions::RestorePurchases first and then this query (App Store purchase test screen)
	PendingPurchaseQueries = Types.Num();
	OnStateChanged.Broadcast();
	for (EOneSdkProductType Type : Types)
	{
		UOneSdkPurchase::QueryPurchases(Type, FOneSdkPurchasesCallback::CreateUObject(this, &USamplePurchaseSubsystem::OnPurchases, Type));
	}
}

void USamplePurchaseSubsystem::OnPurchases(const FOneSdkPurchasesResult& Result, EOneSdkProductType Type)
{
	if (Result.IsOk())
	{
		Log(FString::Printf(TEXT("[QueryPurchases] %s: %d item(s)."), *TypeName(Type), Result.Purchases.Num()));

		// Replace the owned list of this type with what the store returned - cancelled and refunded ones drop out
		for (auto It = Owned.CreateIterator(); It; ++It)
		{
			if (It.Value().ProductType == Type)
			{
				It.RemoveCurrent();
			}
		}
		HandlePurchases(Result.Purchases);
		OnProductsChanged.Broadcast();
	}
	else
	{
		Log(FString::Printf(TEXT("[QueryPurchases] %s failed - %s (%s) %s%s"), *TypeName(Type), *UEnum::GetValueAsString(Result.Status),
			*Result.ErrorCode, *Result.Message, Result.Hint.IsEmpty() ? TEXT("") : *(TEXT("\n  hint: ") + Result.Hint)));
	}

	PendingPurchaseQueries = FMath::Max(0, PendingPurchaseQueries - 1);
	OnStateChanged.Broadcast();
}

void USamplePurchaseSubsystem::OnPurchasesUpdated(const FOneSdkPurchasesResult& Result)
{
	Log(FString::Printf(TEXT("[PurchasesUpdated] %d purchase(s) finished outside the app."), Result.Purchases.Num()));
	HandlePurchases(Result.Purchases);
}

void USamplePurchaseSubsystem::HandlePurchases(const TArray<FOneSdkPurchaseData>& Purchases)
{
	for (const FOneSdkPurchaseData& Purchase : Purchases)
	{
		if (!Purchase.IsValid())
		{
			continue;
		}
		LastPurchase = Purchase;
		if (Purchase.ProductType != EOneSdkProductType::InApp)
		{
			LastSubscription = Purchase;
		}

		if (Purchase.State == EOneSdkPurchaseState::Pending)
		{
			Log(FString::Printf(TEXT("  - %s is pending - granted when it completes (OnPurchasesUpdated)."), *Purchase.ProductId));
			continue;
		}
		if (Purchase.State != EOneSdkPurchaseState::Purchased)
		{
			continue;
		}

		const bool bConsumable = IsConsumable(Purchase);
		if (!bConsumable)
		{
			SetOwned(Purchase);
		}
		if (Purchase.bIsConfirmed)
		{
			continue;
		}
		if (InFlightTokens.Contains(Purchase.PurchaseToken))
		{
			// A purchase result, restore purchases and a purchase outside the app can bring the same purchase at the same time
			Log(FString::Printf(TEXT("  - %s is already being confirmed - skipped."), *Purchase.ProductId));
			continue;
		}
		InFlightTokens.Add(Purchase.PurchaseToken);

		// 1) Grant - a real game grants after its server verified OriginalJson + Signature. This sample adds local gold.
		GrantOnce(Purchase);

		// 2) Confirm - otherwise it is refunded (Play: 3 days) or the purchase comes again
		const FOneSdkPurchaseCallback Done = FOneSdkPurchaseCallback::CreateUObject(this, &USamplePurchaseSubsystem::OnConfirmed, Purchase, bConsumable);
		if (bConsumable)
		{
			Log(FString::Printf(TEXT("  - Consuming %s (OrderId: %s)"), *Purchase.ProductId, *Purchase.OrderId));
			UOneSdkPurchase::Consume(Purchase, Done);
		}
		else
		{
			Log(FString::Printf(TEXT("  - Acknowledging %s (OrderId: %s)"), *Purchase.ProductId, *Purchase.OrderId));
			UOneSdkPurchase::Acknowledge(Purchase, Done);
		}
	}
}

void USamplePurchaseSubsystem::GrantOnce(const FOneSdkPurchaseData& Purchase)
{
	if (SaveData->GrantedTokens.Contains(Purchase.PurchaseToken))
	{
		Log(FString::Printf(TEXT("  - %s was already granted - confirming only."), *Purchase.ProductId));
		return;
	}

	const FSampleProductRow* Row = FindRow(Purchase.ProductId);
	const int32 Quantity = FMath::Max(1, Purchase.Quantity);
	const int64 Gold = Row ? static_cast<int64>(Row->GoldReward) * Quantity : 0;

	SaveData->GoldAmount += Gold;
	SaveData->GrantedTokens.Add(Purchase.PurchaseToken);
	if (SaveData->GrantedTokens.Num() > MaxGrantedTokens)
	{
		SaveData->GrantedTokens.RemoveAt(0, SaveData->GrantedTokens.Num() - MaxGrantedTokens);
	}
	SaveGame();

	if (!Row)
	{
		Log(FString::Printf(TEXT("  - %s is not in the product table - nothing to grant."), *Purchase.ProductId));
	}
	else if (Gold > 0)
	{
		Log(FString::Printf(TEXT("  - Granted %s: Gold +%lld (%d x %d)"), *Purchase.ProductId, Gold, Row->GoldReward, Quantity));
	}
	else
	{
		Log(FString::Printf(TEXT("  - Granted %s: entitlement (no gold)."), *Purchase.ProductId));
	}
	OnGoldChanged.Broadcast(SaveData->GoldAmount);
}

void USamplePurchaseSubsystem::OnConfirmed(const FOneSdkPurchaseResult& Result, FOneSdkPurchaseData Purchase, bool bConsumed)
{
	InFlightTokens.Remove(Purchase.PurchaseToken);

	const FString Tag = FString::Printf(TEXT("[%s]"), bConsumed ? TEXT("Consume") : TEXT("Acknowledge"));
	if (!Result.IsOk())
	{
		// The grant is done - when the same purchase comes again in the next purchase query, only the confirmation is repeated, without a grant
		LogResult(Tag, Result);
		return;
	}

	Log(FString::Printf(TEXT("%s Success - ProductId: %s"), *Tag, *Purchase.ProductId));
	if (bConsumed)
	{
		// A consumed purchase does not come again - remove the grant record
		SaveData->GrantedTokens.Remove(Purchase.PurchaseToken);
		SaveGame();
	}
	else
	{
		Purchase.bIsConfirmed = true;
		SetOwned(Purchase);
		OnProductsChanged.Broadcast();
	}
}

bool USamplePurchaseSubsystem::IsConsumable(const FOneSdkPurchaseData& Purchase) const
{
	if (Purchase.ProductType != EOneSdkProductType::InApp)
	{
		return false; // A subscription cannot be consumed
	}
	const FSampleProductRow* Row = FindRow(Purchase.ProductId);
	return Row ? Row->bConsumable : true;
}

void USamplePurchaseSubsystem::ResolveStoreAction(const FOneSdkPurchaseResult& Result, TFunction<void()> Retry)
{
	// The SDK does not show store actions by itself (a foreground task) - the app resolves them with the extension and repeats the request
	if (UOneStoreExtensions::IsAvailable() && UOneStoreExtensions::CanResolveStoreAction(Result.StoreCode))
	{
		Log(FString::Printf(TEXT("[StoreAction] Store code %d - launching the ONE store flow..."), Result.StoreCode));
		UOneStoreExtensions::ResolveStoreAction(Result.StoreCode, FOneStoreCallback::CreateWeakLambda(this,
			[this, Retry, Result](const FOneStoreResult& Flow)
		{
			if (Flow.IsOk())
			{
				Log(FString::Printf(TEXT("[StoreAction] %s OK - retrying."), *Flow.Operation));
				Retry();
			}
			else
			{
				Log(FString::Printf(TEXT("[StoreAction] %s failed - %s (%s) %s"), *Flow.Operation,
					*UEnum::GetValueAsString(Flow.Status), *Flow.ErrorCode, *Flow.Message));
				if (Flow.Status != EOneStoreStatus::UserCanceled)
				{
					Notify(Result);
				}
			}
		}));
		return;
	}

	Log(FString::Printf(TEXT("[StoreAction] Store code %d - resolve it in the store app and try again."), Result.StoreCode));
	Notify(Result);
}

// ──────────────────────────────────────────────
// Helpers
// ──────────────────────────────────────────────

int64 USamplePurchaseSubsystem::GetGold() const
{
	return SaveData ? SaveData->GoldAmount : 0;
}

TArray<const FSampleProductRow*> USamplePurchaseSubsystem::GetProductRows() const
{
	TArray<const FSampleProductRow*> Rows;
	if (ProductTable)
	{
		ProductTable->GetAllRows<const FSampleProductRow>(TEXT("SamplePurchaseSubsystem"), Rows);
	}
	return Rows;
}

const FSampleProductRow* USamplePurchaseSubsystem::FindRow(const FString& ProductId) const
{
	for (const FSampleProductRow* Row : GetProductRows())
	{
		if (Row->GetProductId(Store) == ProductId)
		{
			return Row;
		}
	}
	return nullptr;
}

TArray<FString> USamplePurchaseSubsystem::GetProductIds(EOneSdkProductType Type) const
{
	TArray<FString> Ids;
	for (const FSampleProductRow* Row : GetProductRows())
	{
		const FString& ProductId = Row->GetProductId(Store);
		if (Row->Type == Type && !ProductId.IsEmpty())
		{
			Ids.AddUnique(ProductId);
		}
	}
	return Ids;
}

TArray<EOneSdkProductType> USamplePurchaseSubsystem::GetPurchaseTypes() const
{
	// INAPP and SUBS are always queried. AUTO (ONE store legacy monthly plan) only when it is in the product table - other stores return FeatureNotSupported
	TArray<EOneSdkProductType> Types = { EOneSdkProductType::InApp, EOneSdkProductType::Subs };
	if (Store == EOneSdkStore::OneStore)
	{
		for (const FSampleProductRow* Row : GetProductRows())
		{
			if (Row->Type == EOneSdkProductType::Auto)
			{
				Types.Add(EOneSdkProductType::Auto);
				break;
			}
		}
	}
	return Types;
}

void USamplePurchaseSubsystem::SetOwned(const FOneSdkPurchaseData& Purchase)
{
	Owned.Add(Purchase.ProductId, Purchase);
}

void USamplePurchaseSubsystem::SaveGame()
{
	UGameplayStatics::SaveGameToSlot(SaveData, SaveSlot, 0);
}

void USamplePurchaseSubsystem::LogResult(const FString& Tag, const FOneSdkPurchaseResult& Result)
{
	Log(Tag + TEXT(" ") + UOneSdkPurchase::DescribePurchaseResult(Result));
}

void USamplePurchaseSubsystem::Notify(const FOneSdkPurchaseResult& Result)
{
	FSampleNotice Notice;
	if (MakeNotice(Result, Notice))
	{
		OnNotice.Broadcast(Notice);
	}
}

void USamplePurchaseSubsystem::Log(const FString& Message)
{
	UE_LOG(LogOneSdkFacadeDemo, Log, TEXT("%s"), *Message);

	LogHistory.Add(Message);
	if (LogHistory.Num() > MaxLogHistory)
	{
		LogHistory.RemoveAt(0, LogHistory.Num() - MaxLogHistory);
	}
	OnLog.Broadcast(Message);
}

void USamplePurchaseSubsystem::ClearLog()
{
	LogHistory.Reset();
	OnLogCleared.Broadcast();
}

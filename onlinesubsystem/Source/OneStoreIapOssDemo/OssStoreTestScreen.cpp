// Copyright One store Co., Ltd.

#include "OssStoreTestScreen.h"
#include "OssLicenseTestScreen.h"
#include "OssProductCellBase.h"
#include "IAPSaveGame.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/VerticalBox.h"
#include "Dom/JsonObject.h"
#include "Engine/DataTable.h"
#include "Engine/Texture2D.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Base64.h"
#include "Misc/DateTime.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

#include "OnlineSubsystem.h"
#include "OnlineSubsystemUtils.h"
#include "OnlineError.h"
#include "Interfaces/OnlineExternalUIInterface.h"
#include "Interfaces/OnlineIdentityInterface.h"
#if WITH_ONESTORE_ONLINE
#include "IONEstoreCommerceExtensions.h"
#include "ONEstoreCommerceTypes.h"
#include "ONEstoreOnlineFunctionLibrary.h"
#endif

#define LOCTEXT_NAMESPACE "OssStoreTestScreen"

namespace
{
	const FLinearColor CommonAccent(0.55f, 0.62f, 1.f);
	const FLinearColor ONEstoreAccent(1.f, 0.25f, 0.33f); // ONE store red
	const FLinearColor BlueprintAccent(0.35f, 0.85f, 0.65f);
	const FLinearColor LabelColor(1.f, 1.f, 1.f);
	const FLinearColor NoticeColor(1.f, 0.82f, 0.35f);

	const TCHAR* const BlueprintDemoMap = TEXT("/Game/Maps/L_BlueprintStock");

	/** Purchase tokens are long - enough of one to tell purchases apart in the log. */
	FString ShortToken(const FString& Token)
	{
		return Token.Len() > 16 ? Token.Left(12) + TEXT("...") : Token;
	}

	/** True when the store already knows this purchase as acknowledged (ONE store receipts carry it in ValidationInfo). */
	bool IsAcknowledged(const FString& ValidationInfo)
	{
#if WITH_ONESTORE_ONLINE
		FONEstoreReceiptValidationInfo Info;
		return FONEstoreReceiptValidationInfo::TryParse(ValidationInfo, Info) && Info.bIsAcknowledged;
#else
		return false;
#endif
	}
}

// ---------------------------------------------------------------- screen

void UOssStoreTestScreen::NativeConstruct()
{
	Super::NativeConstruct();

	// Purchases finished outside the app (promotions, a payment that completed after the game closed) are granted / finalized the same way
	if (IOnlinePurchasePtr Purchase = GetPurchase())
	{
		UnexpectedReceiptHandle = Purchase->AddOnUnexpectedPurchaseReceiptDelegate_Handle(
			FOnUnexpectedPurchaseReceiptDelegate::CreateUObject(this, &UOssStoreTestScreen::OnUnexpectedPurchaseReceipt));
	}

#if WITH_ONESTORE_ONLINE
	// IOnlinePurchase::FinalizePurchase has no completion delegate; the ONE store subsystem reports the consume / acknowledge answer here
	if (IONEstoreCommerceExtensions* CommerceExtensions = IONEstoreCommerceExtensions::Get())
	{
		FinalizeCompleteHandle = CommerceExtensions->OnFinalizeComplete().AddWeakLambda(this,
			[this](EONEstoreFinalizeKind Kind, int32 Code, const FString& Message, const FString& PurchaseToken)
			{
				const TCHAR* What = Kind == EONEstoreFinalizeKind::Consume ? TEXT("consume")
					: Kind == EONEstoreFinalizeKind::Acknowledge ? TEXT("acknowledge") : TEXT("acknowledge (already done)");
				if (Code == 0)
				{
					AddLog(FString::Printf(TEXT("[Finalize] %s OK (%s)"), What, *ShortToken(PurchaseToken)));
				}
				else
				{
					AddLog(FString::Printf(TEXT("[Finalize] %s failed - %s %s (%s)"), What,
						*UONEstoreOnlineFunctionLibrary::DescribeONEstoreResponseCode(Code), *Message, *ShortToken(PurchaseToken)));
				}
			});
	}
#endif

	LoadSave();
	UpdateGoldDisplay();
	LogBuildInfo();
	UpdateButtonStates();

	Connect(); // connect when the screen opens
}

void UOssStoreTestScreen::NativeDestruct()
{
	if (IOnlinePurchasePtr Purchase = GetPurchase())
	{
		Purchase->ClearOnUnexpectedPurchaseReceiptDelegate_Handle(UnexpectedReceiptHandle);
	}
#if WITH_ONESTORE_ONLINE
	if (IONEstoreCommerceExtensions* CommerceExtensions = IONEstoreCommerceExtensions::Get())
	{
		CommerceExtensions->OnFinalizeComplete().Remove(FinalizeCompleteHandle);
	}
#endif
	Super::NativeDestruct();
}

FText UOssStoreTestScreen::GetScreenTitle() const
{
	return LOCTEXT("Title", "원스토어 결제 테스트");
}

FText UOssStoreTestScreen::GetScreenSubtitle() const
{
	const IOnlineSubsystem* Subsystem = Online::GetSubsystem(GetWorld());
	return FText::Format(LOCTEXT("Subtitle", "Unreal Online Subsystem ({0})"),
		FText::FromString(Subsystem ? Subsystem->GetSubsystemName().ToString() : TEXT("none")));
}

void UOssStoreTestScreen::BuildTopBarRight(UHorizontalBox* TopBar)
{
	UImage* Coin = WidgetTree->ConstructWidget<UImage>();
	Coin->SetBrushFromTexture(Texture(TEXT("Coin")), false);
	USizeBox* CoinSize = WidgetTree->ConstructWidget<USizeBox>();
	CoinSize->SetWidthOverride(36.f);
	CoinSize->SetHeightOverride(36.f);
	CoinSize->SetContent(Coin);
	if (UHorizontalBoxSlot* CoinSlot = TopBar->AddChildToHorizontalBox(CoinSize))
	{
		CoinSlot->SetVerticalAlignment(VAlign_Center);
		CoinSlot->SetPadding(FMargin(12.f, 0.f, 8.f, 0.f));
	}
	TextBlock_Gold = MakeText(FText::AsNumber(0), 28, LabelColor);
	if (UHorizontalBoxSlot* GoldSlot = TopBar->AddChildToHorizontalBox(TextBlock_Gold))
	{
		GoldSlot->SetVerticalAlignment(VAlign_Center);
	}
}

void UOssStoreTestScreen::BuildContent(UVerticalBox* Content)
{
	// --- in-app payment (IOnlineStoreV2 / IOnlinePurchase / IOnlineExternalUI)
	UVerticalBox* Common = AddSection(Content, LOCTEXT("PaymentSection", "인앱 결제"), FText::GetEmpty(), CommonAccent);

	UUniformGridPanel* Grid = AddButtonGrid(Common);
	Button_Connect = AddGridButton(Grid, LOCTEXT("Connect", "서비스 연결"), [this]() { Connect(); });
	Button_QueryPurchases = AddGridButton(Grid, LOCTEXT("QueryPurchases", "구매 내역 조회 · 처리"), [this]()
	{
		if (!bIsConnected)
		{
			AddLog(TEXT("[QueryPurchases] Not connected."));
			return;
		}
		QueryUnfinishedPurchases();
	});
	AddGridButton(Grid, LOCTEXT("Login", "로그인"), [this]() { ShowLoginUI(); });
	AddGridButton(Grid, LOCTEXT("ManageSubscriptions", "구독 관리"), [this]() { ShowSubscriptionUI(); });

	AddText(Common, LOCTEXT("InAppProducts", "관리형 상품"), 26, LabelColor);
	ScrollBox_INAPP = WidgetTree->ConstructWidget<UScrollBox>();
	ScrollBox_INAPP->SetOrientation(Orient_Horizontal);
	Common->AddChildToVerticalBox(ScrollBox_INAPP);

	AddText(Common, LOCTEXT("SubscriptionProducts", "구독형 상품"), 26, LabelColor);
	ScrollBox_SUBS = WidgetTree->ConstructWidget<UScrollBox>();
	ScrollBox_SUBS->SetOrientation(Orient_Horizontal);
	Common->AddChildToVerticalBox(ScrollBox_SUBS);

	// --- ONE store features (IONEstoreCommerceExtensions)
	BuildExtensionSection(Content);

	// --- the same flow with the engine's Blueprint nodes
	UVerticalBox* Blueprint = AddSection(Content, LOCTEXT("BlueprintSection", "Blueprint 데모"),
		LOCTEXT("BlueprintSectionDescription", "엔진 기본 In-App Purchase 노드만으로 만든 화면입니다."), BlueprintAccent);
	// Filled and shown by UpdateBlueprintNotice while the subsystem has no signed-in player
	TextBlock_BlueprintNotice = AddText(Blueprint, FText::GetEmpty(), 22, NoticeColor);
	AddWideButton(Blueprint, LOCTEXT("OpenBlueprintDemo", "Blueprint 데모 열기"), [this]() { OpenBlueprintDemo(); });
}

// ---------------------------------------------------------------- accessors (re-fetched per call: never cache interfaces past shutdown)

IOnlineStoreV2Ptr UOssStoreTestScreen::GetStore() const
{
	// OnlineSubsystemUtils has no Online::GetStoreV2Interface helper; go through the subsystem.
	IOnlineSubsystem* Subsystem = Online::GetSubsystem(GetWorld());
	return Subsystem ? Subsystem->GetStoreV2Interface() : nullptr;
}

IOnlinePurchasePtr UOssStoreTestScreen::GetPurchase() const
{
	return Online::GetPurchaseInterface(GetWorld());
}

FUniqueNetIdPtr UOssStoreTestScreen::GetLocalUserId() const
{
	IOnlineIdentityPtr Identity = Online::GetIdentityInterface(GetWorld());
	return Identity.IsValid() ? Identity->GetUniquePlayerId(0) : nullptr;
}

bool UOssStoreTestScreen::HasSignedInPlayer() const
{
	// Not the pointer alone: the engine's Google Play subsystem hands out an empty ID object until the player signs in to
	// Play Games. Its store and purchase interfaces take that ID (this screen works with it), the Blueprint nodes do not.
	const FUniqueNetIdPtr UserId = GetLocalUserId();
	return UserId.IsValid() && UserId->IsValid();
}

// ---------------------------------------------------------------- connect -> offers

void UOssStoreTestScreen::Connect()
{
	if (bQueryingOffers)
	{
		AddLog(TEXT("[Connect] Offer query in progress."));
		return;
	}
	IOnlineStoreV2Ptr Store = GetStore();
	FUniqueNetIdPtr UserId = GetLocalUserId();
	if (!Store.IsValid() || !UserId.IsValid())
	{
		AddLog(TEXT("[Connect] Store interface unavailable (not on Android, or the subsystem is disabled)."));
		return;
	}

	// The subsystem connects on demand - the first offer query is the connect. Later ones refresh titles and prices.
	const TArray<FString> OfferIds = GetProductIds();
	if (OfferIds.IsEmpty())
	{
		AddLog(TEXT("[Connect] No products in the product table (/Game/IAP/DT_Products)."));
		return;
	}
	bQueryingOffers = true;
	UpdateButtonStates();
	AddLog(FString::Printf(TEXT("[Connect] %s (INAPP: %d, SUBS: %d)..."), bIsConnected ? TEXT("Refreshing offers") : TEXT("QueryOffersById"),
		GetProductIds(EOssProductType::InApp).Num(), GetProductIds(EOssProductType::Subscription).Num()));
	Store->QueryOffersById(*UserId, OfferIds, FOnQueryOnlineStoreOffersComplete::CreateUObject(this, &UOssStoreTestScreen::OnQueryOffersComplete));
}

void UOssStoreTestScreen::OnQueryOffersComplete(bool bWasSuccessful, const TArray<FUniqueOfferId>& OfferIds, const FString& Error)
{
	bQueryingOffers = false;
	if (bWasSuccessful)
	{
		AddLog(FString::Printf(TEXT("[Connect] %s %d offer(s) received."), bIsConnected ? TEXT("Refreshed.") : TEXT("Connected."), OfferIds.Num()));
		bIsConnected = true;
		CreateProductCells();
		// Unfinished purchases are refunded or come back - handle them on connect
		QueryUnfinishedPurchases();
	}
	else
	{
		AddLog(FString::Printf(TEXT("[Connect] QueryOffers failed - %s"), *Error));
	}
	UpdateButtonStates();
}

// ---------------------------------------------------------------- purchase

void UOssStoreTestScreen::StartCheckout(const FString& OfferId)
{
	if (!bIsConnected)
	{
		AddLog(TEXT("[Error] Not connected. Press the connect button first."));
		return;
	}
	IOnlinePurchasePtr Purchase = GetPurchase();
	FUniqueNetIdPtr UserId = GetLocalUserId();
	if (!Purchase.IsValid() || !UserId.IsValid())
	{
		AddLog(TEXT("[Purchase] Purchase interface unavailable."));
		return;
	}
	if (bCheckoutInProgress)
	{
		AddLog(TEXT("[Purchase] Another purchase is in progress - waiting for it."));
		return;
	}
	if (OwnedSubscriptions.Contains(OfferId))
	{
		// The store would answer "already owned"; changing or cancelling goes through the store's subscription screen
		AddLog(FString::Printf(TEXT("[Purchase] %s is already subscribed - manage it from the subscription screen."), *OfferId));
		return;
	}

	FPurchaseCheckoutRequest Request;
	Request.AddPurchaseOffer(TEXT(""), OfferId, 1);
	// Comes back unchanged in the receipt (purchaseData) - match it with the order during server validation
	Request.AdditionalCheckoutProperties.Add(TEXT("developerPayload"), FString::Printf(TEXT("sample-%lld"), FDateTime::UtcNow().ToUnixTimestamp()));

	bCheckoutInProgress = true;
	AddLog(FString::Printf(TEXT("[Purchase] Checkout (OfferId: %s, %s)"), *OfferId, IsSubscriptionOffer(OfferId) ? TEXT("SUBS") : TEXT("INAPP")));
	Purchase->Checkout(*UserId, Request, FOnPurchaseCheckoutComplete::CreateUObject(this, &UOssStoreTestScreen::OnCheckoutComplete));
}

void UOssStoreTestScreen::OnCheckoutComplete(const FOnlineError& Result, const TSharedRef<FPurchaseReceipt>& Receipt)
{
	bCheckoutInProgress = false;
	switch (Receipt->TransactionState)
	{
	case EPurchaseTransactionState::Purchased:
		AddLog(FString::Printf(TEXT("[Purchase] Success - TransactionId: %s"), *ShortToken(Receipt->TransactionId)));
		break;
	case EPurchaseTransactionState::Canceled:
		AddLog(TEXT("[Purchase] Canceled by the user."));
		break;
	default:
		AddLog(Result.WasSuccessful()
			? FString::Printf(TEXT("[Purchase] Not purchased yet (transaction state %d)."), static_cast<int32>(Receipt->TransactionState))
			: FString::Printf(TEXT("[Purchase] Failed - %s (%s) %s"), *Result.ErrorCode, *Result.ErrorRaw, *Result.ErrorMessage.ToString()));
		break;
	}
	if (Result.WasSuccessful())
	{
		GrantAndFinalize(*Receipt);
		UpdateCellStates();
	}
}

// ---------------------------------------------------------------- grant / finalize

void UOssStoreTestScreen::QueryUnfinishedPurchases()
{
	if (bQueryingReceipts)
	{
		return; // the query in flight answers this one too
	}
	IOnlinePurchasePtr Purchase = GetPurchase();
	FUniqueNetIdPtr UserId = GetLocalUserId();
	if (!Purchase.IsValid() || !UserId.IsValid())
	{
		AddLog(TEXT("[QueryPurchases] Purchase interface unavailable."));
		return;
	}
	bQueryingReceipts = true;
	UpdateButtonStates();
	// On Android stores this is "restore purchases"
	AddLog(TEXT("[QueryPurchases] QueryReceipts (INAPP and SUBS)..."));
	Purchase->QueryReceipts(*UserId, false, FOnQueryReceiptsComplete::CreateUObject(this, &UOssStoreTestScreen::OnQueryReceiptsComplete));
}

void UOssStoreTestScreen::OnQueryReceiptsComplete(const FOnlineError& Result)
{
	bQueryingReceipts = false;
	UpdateButtonStates();
	if (!Result.WasSuccessful())
	{
		AddLog(FString::Printf(TEXT("[QueryPurchases] Failed - %s (%s)"), *Result.ErrorCode, *Result.ErrorRaw));
		return;
	}
	ProcessKnownReceipts();
}

void UOssStoreTestScreen::OnUnexpectedPurchaseReceipt(const FUniqueNetId& UserId)
{
	AddLog(TEXT("[PurchasesUpdated] A purchase finished outside the app."));
	ProcessKnownReceipts();
}

void UOssStoreTestScreen::ProcessKnownReceipts()
{
	IOnlinePurchasePtr Purchase = GetPurchase();
	FUniqueNetIdPtr UserId = GetLocalUserId();
	if (!Purchase.IsValid() || !UserId.IsValid())
	{
		return;
	}
	TArray<FPurchaseReceipt> Receipts;
	Purchase->GetReceipts(*UserId, Receipts);
	AddLog(FString::Printf(TEXT("[QueryPurchases] %d purchase(s)."), Receipts.Num()));

	// The receipts are everything the user owns right now: a subscription that is not in them has ended
	OwnedSubscriptions.Reset();
	for (const FPurchaseReceipt& Receipt : Receipts)
	{
		GrantAndFinalize(Receipt);
	}
	UpdateCellStates();
}

void UOssStoreTestScreen::GrantAndFinalize(const FPurchaseReceipt& Receipt)
{
	IOnlinePurchasePtr Purchase = GetPurchase();
	FUniqueNetIdPtr UserId = GetLocalUserId();
	if (!Purchase.IsValid() || !UserId.IsValid() || !Save)
	{
		return;
	}
	RememberReceipt(Receipt);

	for (const FPurchaseReceipt::FReceiptOfferEntry& Offer : Receipt.ReceiptOffers)
	{
		const bool bSubscription = IsSubscriptionOffer(Offer.OfferId);
		for (const FPurchaseReceipt::FLineItemInfo& Line : Offer.LineItems)
		{
			if (!Line.IsRedeemable())
			{
				AddLog(FString::Printf(TEXT("  - %s is not a completed purchase - not granted."), *Offer.OfferId));
				continue;
			}
			if (bSubscription)
			{
				OwnedSubscriptions.Add(Offer.OfferId);
			}

			// A real game verifies Line.ValidationInfo (purchaseData + signature) on its server before granting and records
			// the grant there. The sample keeps a local purchase-token set so a purchase is granted once.
			if (!Save->GrantedTokens.Contains(Line.UniqueId))
			{
				// The reward is game data (product table), never the store price
				const FOssProductRow* Row = FindProductRow(Offer.OfferId);
				const int64 Gold = Row ? static_cast<int64>(Row->GoldReward) * FMath::Max(1, Offer.Quantity) : 0;
				Save->GoldAmount += Gold;
				Save->GrantedTokens.Add(Line.UniqueId);
				WriteSave();
				UpdateGoldDisplay();
				AddLog(Row
					? FString::Printf(TEXT("  - %s granted - Gold +%lld"), *Offer.OfferId, Gold)
					: FString::Printf(TEXT("  - %s is not in the product table - no reward."), *Offer.OfferId));
			}

			// An acknowledged subscription needs nothing more; it stays in the receipts while it is active
			if (bSubscription && IsAcknowledged(Line.ValidationInfo))
			{
				AddLog(FString::Printf(TEXT("  - %s: subscription active (acknowledged)."), *Offer.OfferId));
				continue;
			}

			// Consume (INAPP) or acknowledge (SUBS) - the subsystem reads the product type from ValidationInfo
			AddLog(FString::Printf(TEXT("  - FinalizePurchase %s (%s)"), *Offer.OfferId, bSubscription ? TEXT("acknowledge") : TEXT("consume")));
			Purchase->FinalizePurchase(*UserId, Receipt.TransactionId, Line.ValidationInfo);
		}
	}
}

void UOssStoreTestScreen::RememberReceipt(const FPurchaseReceipt& Receipt)
{
	if (Receipt.ReceiptOffers.IsEmpty() || Receipt.TransactionId.IsEmpty())
	{
		return;
	}
	(IsSubscriptionOffer(Receipt.ReceiptOffers[0].OfferId) ? LastSubsReceipt : LastInappReceipt) = Receipt;
}

// ---------------------------------------------------------------- store screens (IOnlineExternalUI)

void UOssStoreTestScreen::ShowLoginUI()
{
	IOnlineExternalUIPtr ExternalUI = Online::GetExternalUIInterface(GetWorld());
	if (!ExternalUI.IsValid())
	{
		AddLog(TEXT("[Login] External UI interface unavailable."));
		return;
	}
	// ONE store: IOnlineIdentity::Login, which runs launchSignInFlow when the store asks for a sign-in
	AddLog(TEXT("[Login] IOnlineExternalUI::ShowLoginUI..."));
	const bool bStarted = ExternalUI->ShowLoginUI(0, true, false, FOnLoginUIClosedDelegate::CreateWeakLambda(this,
		[this](FUniqueNetIdPtr UserId, const int ControllerIndex, const FOnlineError& Error)
		{
			AddLog(FString::Printf(TEXT("[Login] ShowLoginUI -> %s %s"), Error.WasSuccessful() ? TEXT("OK") : TEXT("failed"), *Error.ErrorCode));
			UpdateBlueprintNotice(); // a sign-in gives the Blueprint nodes their player
		}));
	if (!bStarted)
	{
		AddLog(TEXT("[Login] ShowLoginUI is not supported by this subsystem."));
	}
}

void UOssStoreTestScreen::ShowSubscriptionUI()
{
	IOnlineExternalUIPtr ExternalUI = Online::GetExternalUIInterface(GetWorld());
	if (!ExternalUI.IsValid())
	{
		AddLog(TEXT("[Subscriptions] External UI interface unavailable."));
		return;
	}
	// ONE store has no product page; ShowStoreUI opens the subscription management screen. An empty ProductId shows the
	// whole list, a subscription's product ID goes straight to that subscription.
	AddLog(TEXT("[Subscriptions] IOnlineExternalUI::ShowStoreUI..."));
	const bool bStarted = ExternalUI->ShowStoreUI(0, FShowStoreParams(), FOnShowStoreUIClosedDelegate::CreateWeakLambda(this,
		[this](bool bPurchased)
		{
			// The user may have cancelled or resumed a subscription there
			AddLog(TEXT("[Subscriptions] Back from the store screen."));
			if (bIsConnected)
			{
				QueryUnfinishedPurchases();
			}
		}));
	if (!bStarted)
	{
		AddLog(TEXT("[Subscriptions] ShowStoreUI is not supported by this subsystem."));
	}
}

// ---------------------------------------------------------------- product table

TArray<const FOssProductRow*> UOssStoreTestScreen::GetProductRows()
{
	if (!ProductTable)
	{
		ProductTable = LoadObject<UDataTable>(nullptr, TEXT("/Game/IAP/DT_Products.DT_Products"));
	}
	TArray<const FOssProductRow*> Rows;
	if (!ProductTable || ProductTable->GetRowStruct() != FOssProductRow::StaticStruct())
	{
		AddLog(TEXT("[Warning] Product table not found or not FOssProductRow (/Game/IAP/DT_Products)."));
		return Rows;
	}
	ProductTable->GetAllRows<const FOssProductRow>(TEXT("OssStoreTestScreen"), Rows);
	return Rows;
}

TArray<FString> UOssStoreTestScreen::GetProductIds(TOptional<EOssProductType> Type)
{
	const FName Subsystem = GetSubsystemName();
	TArray<FString> Ids;
	for (const FOssProductRow* Row : GetProductRows())
	{
		const FString& Id = Row->GetProductId(Subsystem);
		if (!Id.IsEmpty() && (!Type.IsSet() || Row->Type == Type.GetValue()))
		{
			Ids.AddUnique(Id);
		}
	}
	return Ids;
}

const FOssProductRow* UOssStoreTestScreen::FindProductRow(const FString& OfferId)
{
	const FName Subsystem = GetSubsystemName();
	for (const FOssProductRow* Row : GetProductRows())
	{
		if (Row->GetProductId(Subsystem) == OfferId)
		{
			return Row;
		}
	}
	return nullptr;
}

bool UOssStoreTestScreen::IsSubscriptionOffer(const FString& OfferId)
{
	const FOssProductRow* Row = FindProductRow(OfferId);
	return Row && Row->Type == EOssProductType::Subscription;
}

FName UOssStoreTestScreen::GetSubsystemName() const
{
	const IOnlineSubsystem* Subsystem = Online::GetSubsystem(GetWorld());
	return Subsystem ? Subsystem->GetSubsystemName() : NAME_None;
}

// ---------------------------------------------------------------- ONE store extensions

void UOssStoreTestScreen::BuildExtensionSection(UVerticalBox* Content)
{
	UVerticalBox* Section = AddSection(Content, LOCTEXT("ExtensionSection", "원스토어 기능"), FText::GetEmpty(), ONEstoreAccent);

#if WITH_ONESTORE_ONLINE
	UUniformGridPanel* Grid = AddButtonGrid(Section);
	const bool bAvailable = IONEstoreCommerceExtensions::Get() != nullptr;
	auto AddExtensionButton = [this, Grid, bAvailable](const FText& Label, TFunction<void()> OnClick)
	{
		AddGridButton(Grid, Label, [this, OnClick = MoveTemp(OnClick)]()
		{
			if (IONEstoreCommerceExtensions::Get())
			{
				OnClick();
			}
			else
			{
				AddLog(TEXT("[ONE store] The ONE store subsystem is not running."));
			}
		})->SetIsEnabled(bAvailable);
	};

	AddExtensionButton(LOCTEXT("AppLicense", "앱 라이선스 (ALC)"), [this]() { OpenLicenseScreen(); });

	AddExtensionButton(LOCTEXT("UpdateOrInstall", "업데이트 · 설치"), [this]()
	{
		AddLog(TEXT("[ONE store] launchUpdateOrInstallFlow..."));
		IONEstoreCommerceExtensions::Get()->LaunchUpdateOrInstall(FOnONEstoreFlowComplete::CreateWeakLambda(this, [this](int32 Code, const FString& Message)
		{
			AddLog(FString::Printf(TEXT("[ONE store] launchUpdateOrInstallFlow -> %s"), Code == 0 ? TEXT("OK") : *UONEstoreOnlineFunctionLibrary::DescribeONEstoreResponseCode(Code)));
		}));
	});

	AddExtensionButton(LOCTEXT("StoreCode", "스토어 코드 (S2S)"), [this]()
	{
		AddLog(TEXT("[ONE store] getStoreInfo..."));
		IONEstoreCommerceExtensions::Get()->QueryStoreInfo(FOnONEstoreStoreInfoComplete::CreateWeakLambda(this, [this](int32 Code, const FString& Message, const FString& StoreCode)
		{
			if (Code == 0)
			{
				AddLog(FString::Printf(TEXT("[ONE store] storeCode: %s"), *StoreCode));
			}
			else
			{
				AddLog(FString::Printf(TEXT("[ONE store] getStoreInfo failed - %s %s"), *UONEstoreOnlineFunctionLibrary::DescribeONEstoreResponseCode(Code), *Message));
			}
		}));
	});

	AddExtensionButton(LOCTEXT("StoreType", "설치 스토어"), [this]()
	{
		AddLog(FString::Printf(TEXT("[ONE store] storeType: %s"), *UEnum::GetValueAsString(IONEstoreCommerceExtensions::Get()->GetStoreType())));
	});

	AddExtensionButton(LOCTEXT("LastPayload", "마지막 구매 Payload"), [this]() { LogLastPurchasePayload(); });

	// The standard route is 구독 관리 above (IOnlineExternalUI::ShowStoreUI); this one passes a purchase token directly
	AddExtensionButton(LOCTEXT("ManageLastSubscription", "마지막 구독 관리"), [this]()
	{
		if (!LastSubsReceipt.IsSet())
		{
			AddLog(TEXT("[ONE store] No subscription yet - buy or query purchases first."));
			return;
		}
		AddLog(FString::Printf(TEXT("[ONE store] launchManageSubscription (%s)"), *LastSubsReceipt->ReceiptOffers[0].OfferId));
		IONEstoreCommerceExtensions::Get()->LaunchManageSubscription(LastSubsReceipt->TransactionId);
	});
#else
	AddText(Section, LOCTEXT("NoONEstorePlugin", "이 빌드에는 원스토어 플러그인이 없습니다 (Google Play 패키지)."), 22, NoticeColor);
#endif
}

void UOssStoreTestScreen::OpenLicenseScreen()
{
	if (OpenScreen(LicenseScreenClass ? LicenseScreenClass.Get() : UOssLicenseTestScreen::StaticClass()))
	{
		AddLog(TEXT("[ONE store] License (ALC) test opened."));
	}
}

void UOssStoreTestScreen::LogLastPurchasePayload()
{
#if WITH_ONESTORE_ONLINE
	const TOptional<FPurchaseReceipt>& Receipt = LastInappReceipt.IsSet() ? LastInappReceipt : LastSubsReceipt;
	if (!Receipt.IsSet())
	{
		AddLog(TEXT("[ONE store] No purchase yet - buy or query purchases first."));
		return;
	}
	const FPurchaseReceipt::FReceiptOfferEntry& Offer = Receipt->ReceiptOffers[0];

	// ValidationInfo JSON -> purchaseData (Base64 of the signed ONE store JSON) -> developerPayload
	FString Payload;
	FONEstoreReceiptValidationInfo Info;
	FString PurchaseJson;
	TSharedPtr<FJsonObject> Object;
	if (!Offer.LineItems.IsEmpty() && FONEstoreReceiptValidationInfo::TryParse(Offer.LineItems[0].ValidationInfo, Info)
		&& FBase64::Decode(Info.PurchaseData, PurchaseJson)
		&& FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(PurchaseJson), Object) && Object.IsValid())
	{
		Object->TryGetStringField(TEXT("developerPayload"), Payload);
		AddLog(FString::Printf(TEXT("[ONE store] %s developerPayload: \"%s\""), *Offer.OfferId, *Payload));
	}
	else
	{
		AddLog(FString::Printf(TEXT("[ONE store] %s: no purchaseData in the receipt"), *Offer.OfferId));
	}
#endif
}

// ---------------------------------------------------------------- helpers

void UOssStoreTestScreen::LogBuildInfo()
{
	IOnlineSubsystem* Subsystem = Online::GetSubsystem(GetWorld());
	AddLog(FString::Printf(TEXT("[Build] Online subsystem: %s"), Subsystem ? *Subsystem->GetSubsystemName().ToString() : TEXT("none")));
#if WITH_ONESTORE_ONLINE
	AddLog(FString::Printf(TEXT("[Build] ONE store extensions: %s"), IONEstoreCommerceExtensions::Get() ? TEXT("available") : TEXT("not running")));
#else
	AddLog(TEXT("[Build] ONE store plugin is not in this build."));
#endif
}

void UOssStoreTestScreen::CreateProductCells()
{
	if (!ProductItemCellClass)
	{
		ProductItemCellClass = LoadClass<UOssProductCellBase>(nullptr, TEXT("/Game/UI/ProductItemCell.ProductItemCell_C"));
	}
	const TSubclassOf<UOssProductCellBase> CellClass = ProductItemCellClass ? ProductItemCellClass.Get() : UOssProductCellBase::StaticClass();
	IOnlineStoreV2Ptr Store = GetStore();
	if (!Store.IsValid())
	{
		return;
	}

	ScrollBox_INAPP->ClearChildren();
	ScrollBox_SUBS->ClearChildren();
	ProductCells.Reset();

	// Table order (offers not in the table go last)
	const TArray<FString> Order = GetProductIds();
	TArray<FOnlineStoreOfferRef> Offers;
	Store->GetOffers(Offers);
	Offers.Sort([&Order](const FOnlineStoreOfferRef& A, const FOnlineStoreOfferRef& B)
	{
		const int32 IndexA = Order.IndexOfByKey(A->OfferId);
		const int32 IndexB = Order.IndexOfByKey(B->OfferId);
		return (IndexA == INDEX_NONE ? MAX_int32 : IndexA) < (IndexB == INDEX_NONE ? MAX_int32 : IndexB);
	});

	for (const FOnlineStoreOfferRef& Offer : Offers)
	{
		UOssProductCellBase* Cell = CreateWidget<UOssProductCellBase>(this, CellClass);
		if (!Cell)
		{
			continue;
		}
		// Title and price come from the store offer; the picture is game data from the product table
		const FOssProductRow* Row = FindProductRow(Offer->OfferId);
		Cell->InitializeCell(Offer);
		Cell->OnCellClicked.BindUObject(this, &UOssStoreTestScreen::StartCheckout);
		Cell->SetThumbnailTexture(Row ? Row->Icon.LoadSynchronous() : nullptr);
		(Row && Row->Type == EOssProductType::Subscription ? ScrollBox_SUBS : ScrollBox_INAPP)->AddChild(Cell);
		ProductCells.Add(Cell);
	}
	UpdateCellStates();
}

void UOssStoreTestScreen::UpdateCellStates()
{
	for (UOssProductCellBase* Cell : ProductCells)
	{
		if (Cell)
		{
			Cell->SetOwned(OwnedSubscriptions.Contains(Cell->GetOfferId()));
		}
	}
}

void UOssStoreTestScreen::UpdateBlueprintNotice()
{
	if (!TextBlock_BlueprintNotice)
	{
		return;
	}
	// UInAppPurchaseQueryCallbackProxy2 and the other engine nodes stop with "Invalid UniqueNetId" before they reach the store
	// when the subsystem has no signed-in player, and the Blueprint only gets OnFailure. Say why before the user goes there.
	if (HasSignedInPlayer())
	{
		TextBlock_BlueprintNotice->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	const FName Subsystem = GetSubsystemName();
	FText Notice = FText::Format(LOCTEXT("BlueprintNeedsSignIn",
		"엔진의 In-App Purchase 노드는 로그인된 플레이어가 있어야 스토어를 호출합니다. 지금({0})은 로그인된 플레이어가 없어서 Blueprint 데모의 조회와 구매가 실패합니다. 위의 로그인을 먼저 누르세요."),
		FText::FromName(Subsystem));
	if (Subsystem == GOOGLEPLAY_SUBSYSTEM)
	{
		Notice = FText::Format(LOCTEXT("BlueprintNeedsPlayGames", "{0} Google Play는 Play Games 서비스 설정(프로젝트 설정 > Android > Google Play Services)이 있어야 로그인됩니다."), Notice);
	}
	TextBlock_BlueprintNotice->SetText(Notice);
	TextBlock_BlueprintNotice->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
}

void UOssStoreTestScreen::OpenBlueprintDemo()
{
	AddLog(FString::Printf(TEXT("[Blueprint] Opening %s"), BlueprintDemoMap));
	UGameplayStatics::OpenLevel(this, FName(BlueprintDemoMap));
}

void UOssStoreTestScreen::UpdateButtonStates()
{
	if (Button_Connect)
	{
		// Once connected the same button refreshes the offers
		Button_Connect->SetIsEnabled(!bQueryingOffers);
		SetButtonLabel(Button_Connect, bIsConnected ? LOCTEXT("RefreshOffers", "상품 새로고침") : LOCTEXT("Connect", "서비스 연결"));
	}
	if (Button_QueryPurchases)
	{
		Button_QueryPurchases->SetIsEnabled(bIsConnected && !bQueryingOffers && !bQueryingReceipts);
	}
	UpdateBlueprintNotice(); // a store can sign the player in while it connects
}

void UOssStoreTestScreen::LoadSave()
{
	if (UGameplayStatics::DoesSaveGameExist(UIAPSaveGame::SlotName(), 0))
	{
		Save = Cast<UIAPSaveGame>(UGameplayStatics::LoadGameFromSlot(UIAPSaveGame::SlotName(), 0));
	}
	if (!Save)
	{
		Save = Cast<UIAPSaveGame>(UGameplayStatics::CreateSaveGameObject(UIAPSaveGame::StaticClass()));
	}
}

void UOssStoreTestScreen::WriteSave()
{
	if (Save)
	{
		UGameplayStatics::SaveGameToSlot(Save, UIAPSaveGame::SlotName(), 0);
	}
}

void UOssStoreTestScreen::UpdateGoldDisplay()
{
	if (TextBlock_Gold)
	{
		TextBlock_Gold->SetText(FText::AsNumber(Save ? Save->GoldAmount : 0));
	}
}

#undef LOCTEXT_NAMESPACE

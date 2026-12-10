// Copyright One store Co., Ltd.

#include "IOS/OneSdkBridgeIOS.h"

#if PLATFORM_IOS

#include "OneSdkBridge.h"
#include "OneSdkPurchaseJson.h"
#include "Dom/JsonValue.h"
#include "HAL/CriticalSection.h"
#include "Misc/ScopeLock.h"

// The Swift-generated headers only import their dependencies when Clang modules are on, and UE builds without modules.
#import <Foundation/Foundation.h>
#import <UIKit/UIKit.h>
#import <OneSDKPurchaseAPI/OneSDKPurchaseAPI-Swift.h>
#import <OneSDK/OneSDK-Swift.h>

/** Receives purchases completed outside the app (ONEsdk calls it on the main thread) */
@interface OneSdkUnrealPurchasesListener : NSObject <ONEPurchasesUpdatedListener>
@end

/** Receives App Store promoted purchases - the product the user picked on the App Store page (main thread, iOS 16.4+) */
@interface OneSdkUnrealPromotedPurchaseListener : NSObject <ONEAppStorePromotedPurchaseListener>
@end

// This file is compiled without ARC (the UE default): objects made with alloc are autoreleased, and the caches are never freed.
namespace OneSdkBridgeIOS
{
namespace
{
	const TCHAR* const AppStoreId = TEXT("appstore");

	// The ONEsdk iOS enums have the same order as the Unreal enums, so the names come from OneSdkPurchaseJson
	static_assert(static_cast<int32>(ONEPurchaseStatusOk) == static_cast<int32>(EOneSdkPurchaseStatus::Ok), "ONEPurchaseStatus must match EOneSdkPurchaseStatus");
	static_assert(static_cast<int32>(ONEPurchaseStatusStoreActionRequired) == static_cast<int32>(EOneSdkPurchaseStatus::StoreActionRequired), "ONEPurchaseStatus must match EOneSdkPurchaseStatus");
	static_assert(static_cast<int32>(ONEPurchaseStatusNotInitialized) == static_cast<int32>(EOneSdkPurchaseStatus::NotInitialized), "ONEPurchaseStatus must match EOneSdkPurchaseStatus");
	static_assert(static_cast<int32>(ONEProductTypeAuto) == static_cast<int32>(EOneSdkProductType::Auto), "ONEProductType must match EOneSdkProductType");

	// =====================================================================
	// Kept objects - Product ID -> ONEProductDetails (needed to purchase), purchase token -> ONEPurchaseData (needed to confirm and
	// for extensions). Written on the main thread; value reads come from the game thread, so access is locked.
	// =====================================================================

	FCriticalSection CacheLock;

	NSMutableDictionary<NSString*, ONEProductDetails*>* ProductCache()
	{
		static NSMutableDictionary<NSString*, ONEProductDetails*>* Cache = [[NSMutableDictionary alloc] init];
		return Cache;
	}

	NSMutableDictionary<NSString*, ONEPurchaseData*>* PurchaseCache()
	{
		static NSMutableDictionary<NSString*, ONEPurchaseData*>* Cache = [[NSMutableDictionary alloc] init];
		return Cache;
	}

	ONEProductDetails* FindProduct(const FString& ProductId)
	{
		FScopeLock Lock(&CacheLock);
		return [[[ProductCache() objectForKey:ProductId.GetNSString()] retain] autorelease];
	}

	ONEPurchaseData* FindPurchase(const FString& Token)
	{
		if (Token.IsEmpty())
		{
			return nil;
		}
		FScopeLock Lock(&CacheLock);
		return [[[PurchaseCache() objectForKey:Token.GetNSString()] retain] autorelease];
	}

	// =====================================================================
	// Arguments (JSON from C++)
	// =====================================================================

	FString StringArg(const TSharedPtr<FJsonObject>& Json, const TCHAR* Key)
	{
		FString Value;
		if (Json.IsValid())
		{
			Json->TryGetStringField(Key, Value);
		}
		return Value;
	}

	TSharedPtr<FJsonObject> ObjectArg(const TSharedPtr<FJsonObject>& Json, const TCHAR* Key)
	{
		const TSharedPtr<FJsonObject>* Value = nullptr;
		if (Json.IsValid() && Json->TryGetObjectField(Key, Value) && Value)
		{
			return *Value;
		}
		return nullptr;
	}

	ONEProductType ProductTypeArg(const TSharedPtr<FJsonObject>& Json)
	{
		return static_cast<ONEProductType>(static_cast<NSInteger>(OneSdkPurchaseJson::ParseProductType(StringArg(Json, TEXT("productType")))));
	}

	ONEReplacementMode ReplacementModeArg(const FString& Name)
	{
		if (Name == TEXT("CHARGE_PRORATED_PRICE")) return ONEReplacementModeChargeProratedPrice;
		if (Name == TEXT("WITHOUT_PRORATION")) return ONEReplacementModeWithoutProration;
		if (Name == TEXT("DEFERRED")) return ONEReplacementModeDeferred;
		if (Name == TEXT("CHARGE_FULL_PRICE")) return ONEReplacementModeChargeFullPrice;
		return ONEReplacementModeWithTimeProration;
	}

	/** Token of the "purchase" argument */
	FString PurchaseTokenArg(const TSharedRef<FJsonObject>& Args)
	{
		return StringArg(ObjectArg(Args, TEXT("purchase")), TEXT("purchaseToken"));
	}

	// =====================================================================
	// ONEsdk results -> JSON (the shape C++ reads, same as OneSdkBridge.java). Received objects are kept for later calls
	// =====================================================================

	FString ToFString(NSString* Text)
	{
		return Text != nil ? FString(Text) : FString();
	}

	FString StatusName(ONEPurchaseStatus Status)
	{
		const NSInteger Value = static_cast<NSInteger>(Status);
		if (Value < 0 || Value > static_cast<NSInteger>(EOneSdkPurchaseStatus::NotInitialized))
		{
			return TEXT("ERROR");
		}
		return OneSdkPurchaseJson::PurchaseStatusName(static_cast<EOneSdkPurchaseStatus>(Value));
	}

	FString ProductTypeName(ONEProductType Type)
	{
		return OneSdkPurchaseJson::ProductTypeName(static_cast<EOneSdkProductType>(static_cast<NSInteger>(Type)));
	}

	const TCHAR* PurchaseStateName(ONEPurchaseState State)
	{
		switch (State)
		{
		case ONEPurchaseStatePending: return TEXT("PENDING");
		case ONEPurchaseStateCanceled: return TEXT("CANCELED");
		case ONEPurchaseStateRefunded: return TEXT("REFUNDED");
		default: return TEXT("PURCHASED");
		}
	}

	TSharedRef<FJsonObject> Diagnostics(ONEPurchaseStatus Status, NSString* Store, NSString* Operation, NSInteger StoreCode,
		NSString* StoreCodeName, NSString* Message, NSString* ErrorCode)
	{
		TSharedRef<FJsonObject> Json = MakeShared<FJsonObject>();
		Json->SetStringField(TEXT("status"), StatusName(Status));
		Json->SetStringField(TEXT("store"), ToFString(Store));
		Json->SetStringField(TEXT("operation"), ToFString(Operation));
		Json->SetNumberField(TEXT("storeCode"), static_cast<double>(StoreCode));
		Json->SetStringField(TEXT("storeCodeName"), ToFString(StoreCodeName));
		Json->SetStringField(TEXT("message"), ToFString(Message));
		Json->SetStringField(TEXT("errorCode"), ToFString(ErrorCode));
		return Json;
	}

	TSharedRef<FJsonObject> ToJson(ONEProductDetails* Product)
	{
		{
			FScopeLock Lock(&CacheLock);
			[ProductCache() setObject:Product forKey:Product.productId];
		}
		TSharedRef<FJsonObject> Json = MakeShared<FJsonObject>();
		Json->SetStringField(TEXT("productId"), ToFString(Product.productId));
		Json->SetStringField(TEXT("type"), ProductTypeName(Product.type));
		Json->SetStringField(TEXT("title"), ToFString(Product.title));
		Json->SetStringField(TEXT("description"), ToFString(Product.productDescription));
		Json->SetStringField(TEXT("formattedPrice"), ToFString(Product.formattedPrice));
		Json->SetNumberField(TEXT("priceMicros"), static_cast<double>(Product.priceMicros));
		Json->SetStringField(TEXT("currencyCode"), ToFString(Product.currencyCode));
		Json->SetStringField(TEXT("originalJson"), ToFString(Product.originalJson));

		ONESubscriptionDetails* Subscription = Product.subscription;
		if (Subscription != nil)
		{
			TSharedRef<FJsonObject> Sub = MakeShared<FJsonObject>();
			Sub->SetStringField(TEXT("billingPeriod"), ToFString(Subscription.billingPeriod));
			Sub->SetStringField(TEXT("freeTrialPeriod"), ToFString(Subscription.freeTrialPeriod));
			Sub->SetStringField(TEXT("introductoryPrice"), ToFString(Subscription.introductoryPrice));
			Sub->SetNumberField(TEXT("introductoryPriceMicros"), static_cast<double>(Subscription.introductoryPriceMicros));
			Sub->SetStringField(TEXT("introductoryPricePeriod"), ToFString(Subscription.introductoryPricePeriod));
			Sub->SetStringField(TEXT("gracePeriod"), ToFString(Subscription.gracePeriod));
			Json->SetObjectField(TEXT("subscription"), Sub);
		}
		return Json;
	}

	TSharedRef<FJsonObject> ToJson(ONEPurchaseData* Purchase)
	{
		{
			FScopeLock Lock(&CacheLock);
			[PurchaseCache() setObject:Purchase forKey:Purchase.purchaseToken];
		}
		TSharedRef<FJsonObject> Json = MakeShared<FJsonObject>();
		Json->SetStringField(TEXT("productId"), ToFString(Purchase.productId));
		Json->SetStringField(TEXT("productType"), ProductTypeName(Purchase.productType));
		Json->SetStringField(TEXT("purchaseToken"), ToFString(Purchase.purchaseToken));
		Json->SetStringField(TEXT("orderId"), ToFString(Purchase.orderId));
		Json->SetStringField(TEXT("state"), PurchaseStateName(Purchase.state));
		Json->SetBoolField(TEXT("isConfirmed"), Purchase.isConfirmed);
		Json->SetBoolField(TEXT("isAutoRenewing"), Purchase.isAutoRenewing);
		// ms since the Unix epoch, as on Android
		Json->SetNumberField(TEXT("purchaseTime"), FMath::FloorToDouble([Purchase.purchaseTime timeIntervalSince1970] * 1000.0));
		Json->SetNumberField(TEXT("quantity"), static_cast<double>(Purchase.quantity));
		Json->SetStringField(TEXT("originalJson"), ToFString(Purchase.originalJson));
		Json->SetStringField(TEXT("signature"), ToFString(Purchase.signature));
		return Json;
	}

	TSharedRef<FJsonObject> ToJson(ONEPurchaseResult* Result)
	{
		TSharedRef<FJsonObject> Json = Diagnostics(Result.status, Result.store, Result.operation, Result.storeCode,
			Result.storeCodeName, Result.message, Result.errorCode);
		Json->SetStringField(TEXT("hint"), ToFString(Result.hint));
		if (Result.purchase != nil)
		{
			Json->SetObjectField(TEXT("purchase"), ToJson(Result.purchase));
		}
		return Json;
	}

	TSharedRef<FJsonObject> ToJson(ONEProductDetailsResult* Result)
	{
		TSharedRef<FJsonObject> Json = Diagnostics(Result.status, Result.store, Result.operation, Result.storeCode,
			Result.storeCodeName, Result.message, Result.errorCode);
		Json->SetStringField(TEXT("hint"), ToFString(Result.hint));
		TArray<TSharedPtr<FJsonValue>> Items;
		for (ONEProductDetails* Product in Result.productDetails)
		{
			Items.Add(MakeShared<FJsonValueObject>(ToJson(Product)));
		}
		Json->SetArrayField(TEXT("productDetails"), Items);
		return Json;
	}

	TSharedRef<FJsonObject> ToJson(ONEPurchasesResult* Result)
	{
		TSharedRef<FJsonObject> Json = Diagnostics(Result.status, Result.store, Result.operation, Result.storeCode,
			Result.storeCodeName, Result.message, Result.errorCode);
		Json->SetStringField(TEXT("hint"), ToFString(Result.hint));
		TArray<TSharedPtr<FJsonValue>> Items;
		for (ONEPurchaseData* Purchase in Result.purchases)
		{
			Items.Add(MakeShared<FJsonValueObject>(ToJson(Purchase)));
		}
		Json->SetArrayField(TEXT("purchases"), Items);
		return Json;
	}

	TSharedRef<FJsonObject> ToJson(ONEAppStoreResult* Result)
	{
		return Diagnostics(Result.status, Result.store, Result.operation, Result.storeCode,
			Result.storeCodeName, Result.message, Result.errorCode);
	}

	/** Result made by this bridge before calling ONEsdk - errorCode is "ONESDK-<status>", as in ONEsdk */
	TSharedRef<FJsonObject> Local(const FString& Operation, const TCHAR* Status, const FString& Message)
	{
		const bool bOk = FCString::Strcmp(Status, TEXT("OK")) == 0;
		if (!bOk)
		{
			UE_LOG(LogOneSdk, Warning, TEXT("[purchase] %s failed: error=ONESDK-%s msg=\"%s\""), *Operation, Status, *Message);
		}
		TSharedRef<FJsonObject> Json = MakeShared<FJsonObject>();
		Json->SetStringField(TEXT("status"), Status);
		Json->SetStringField(TEXT("store"), AppStoreId);
		Json->SetStringField(TEXT("operation"), Operation);
		Json->SetNumberField(TEXT("storeCode"), bOk ? 0 : -1);
		Json->SetStringField(TEXT("storeCodeName"), Status);
		Json->SetStringField(TEXT("message"), Message);
		Json->SetStringField(TEXT("errorCode"), bOk ? FString() : FString(TEXT("ONESDK-")) + Status);
		return Json;
	}

	TSharedRef<FJsonObject> WithOperation(TSharedRef<FJsonObject> Json, const FString& Operation)
	{
		Json->SetStringField(TEXT("operation"), Operation);
		return Json;
	}

	void Send(const FDone& Done, const TSharedRef<FJsonObject>& Result)
	{
		if (Done)
		{
			Done(Result);
		}
	}

	// =====================================================================
	// Purchase - everything below runs on the main thread.
	// Parameters are taken by value so the blocks copy them (a block does not copy what a reference refers to).
	// =====================================================================

	/** The scene that shows the purchase sheet - the active one, otherwise any window scene */
	UIWindowScene* ActiveScene()
	{
		UIWindowScene* Fallback = nil;
		for (UIScene* Scene in UIApplication.sharedApplication.connectedScenes)
		{
			if (![Scene isKindOfClass:[UIWindowScene class]])
			{
				continue;
			}
			if (Scene.activationState == UISceneActivationStateForegroundActive)
			{
				return (UIWindowScene*)Scene;
			}
			if (Fallback == nil)
			{
				Fallback = (UIWindowScene*)Scene;
			}
		}
		return Fallback;
	}

	id<ONEAppStoreExtensions> AppStoreExtensions()
	{
		return (id<ONEAppStoreExtensions>)[[ONESdk purchase] storeExtensions:@protocol(ONEAppStoreExtensions)];
	}

	void QueryProductDetails(TSharedRef<FJsonObject> Args, FDone Done)
	{
		NSMutableArray<NSString*>* Ids = [NSMutableArray array];
		const TArray<TSharedPtr<FJsonValue>>* Items = nullptr;
		if (Args->TryGetArrayField(TEXT("productIds"), Items) && Items)
		{
			for (const TSharedPtr<FJsonValue>& Item : *Items)
			{
				if (Item.IsValid())
				{
					[Ids addObject:Item->AsString().GetNSString()];
				}
			}
		}
		[[ONESdk purchase] queryProductDetails:Ids type:ProductTypeArg(Args) callback:^(ONEProductDetailsResult* Queried)
		{
			Send(Done, ToJson(Queried));
		}];
	}

	void LaunchPurchase(ONEProductDetails* Product, TSharedRef<FJsonObject> Args, FDone Done)
	{
		UIWindowScene* Scene = ActiveScene();
		if (Scene == nil)
		{
			Send(Done, Local(TEXT("purchase"), TEXT("ERROR"), TEXT("no window scene to show the purchase sheet")));
			return;
		}

		int32 Quantity = 1;
		Args->TryGetNumberField(TEXT("quantity"), Quantity);

		ONESubscriptionUpdate* Update = nil;
		const TSharedPtr<FJsonObject> UpdateArgs = ObjectArg(Args, TEXT("subscriptionUpdate"));
		if (UpdateArgs.IsValid())
		{
			ONEPurchaseData* OldPurchase = FindPurchase(StringArg(ObjectArg(UpdateArgs, TEXT("oldPurchase")), TEXT("purchaseToken")));
			if (OldPurchase == nil)
			{
				Send(Done, Local(TEXT("purchase"), TEXT("DEVELOPER_ERROR"), TEXT("subscriptionUpdate: old purchase not found — query purchases first")));
				return;
			}
			Update = [[[ONESubscriptionUpdate alloc] initWithOldPurchase:OldPurchase
				replacementMode:ReplacementModeArg(StringArg(UpdateArgs, TEXT("replacementMode")))] autorelease];
		}

		// Only the App Store options are sent - the ONE store and Google Play options do not apply here
		ONEAppStorePurchaseOptions* Options = nil;
		const TSharedPtr<FJsonObject> OptionArgs = ObjectArg(Args, TEXT("appStore"));
		if (OptionArgs.IsValid())
		{
			const FString TokenText = StringArg(OptionArgs, TEXT("appAccountToken"));
			bool bAskToBuy = false;
			OptionArgs->TryGetBoolField(TEXT("simulatesAskToBuyInSandbox"), bAskToBuy);

			NSUUID* AccountToken = nil;
			if (!TokenText.IsEmpty())
			{
				AccountToken = [[[NSUUID alloc] initWithUUIDString:TokenText.GetNSString()] autorelease];
				if (AccountToken == nil)
				{
					Send(Done, Local(TEXT("purchase"), TEXT("DEVELOPER_ERROR"), TEXT("appAccountToken is not a UUID: ") + TokenText));
					return;
				}
			}
			if (AccountToken != nil || bAskToBuy)
			{
				Options = [[[ONEAppStorePurchaseOptions alloc] initWithAppAccountToken:AccountToken simulatesAskToBuyInSandbox:bAskToBuy] autorelease];
			}
		}

		ONEPurchaseParams* Params = [[[ONEPurchaseParams alloc] initWithProduct:Product quantity:FMath::Max(1, Quantity)
			subscriptionUpdate:Update storeOptions:Options] autorelease];
		[[ONESdk purchase] purchase:Params from:Scene callback:^(ONEPurchaseResult* Purchased)
		{
			Send(Done, ToJson(Purchased));
		}];
	}

	/** PurchaseParams is built from ProductDetails. For a product not queried yet, query it once, then purchase */
	void Purchase(TSharedRef<FJsonObject> Args, FDone Done)
	{
		const FString ProductId = StringArg(Args, TEXT("productId"));
		ONEProductDetails* Product = FindProduct(ProductId);
		if (Product != nil)
		{
			LaunchPurchase(Product, Args, Done);
			return;
		}
		[[ONESdk purchase] queryProductDetails:@[ ProductId.GetNSString() ] type:ProductTypeArg(Args) callback:^(ONEProductDetailsResult* Queried)
		{
			const TSharedRef<FJsonObject> QueriedJson = ToJson(Queried); // keeps them
			ONEProductDetails* Found = FindProduct(ProductId);
			if (Found != nil)
			{
				LaunchPurchase(Found, Args, Done);
			}
			else if (Queried.status != ONEPurchaseStatusOk)
			{
				Send(Done, WithOperation(QueriedJson, TEXT("purchase")));
			}
			else
			{
				Send(Done, Local(TEXT("purchase"), TEXT("ITEM_UNAVAILABLE"), TEXT("product not found: ") + ProductId));
			}
		}];
	}

	/** Runs Action with the kept PurchaseData; if missing, queries that product type once to find it */
	void WithPurchaseData(FString Operation, FString Token, ONEProductType Type, FDone Done, void (^Action)(ONEPurchaseData* Data))
	{
		ONEPurchaseData* Kept = FindPurchase(Token);
		if (Kept != nil)
		{
			Action(Kept);
			return;
		}
		if (Token.IsEmpty())
		{
			Send(Done, Local(Operation, TEXT("DEVELOPER_ERROR"), TEXT("purchase has no purchaseToken")));
			return;
		}
		[[ONESdk purchase] queryPurchases:Type callback:^(ONEPurchasesResult* Queried)
		{
			const TSharedRef<FJsonObject> QueriedJson = ToJson(Queried); // keeps them
			ONEPurchaseData* Found = FindPurchase(Token);
			if (Found != nil)
			{
				Action(Found);
			}
			else if (Queried.status != ONEPurchaseStatusOk)
			{
				Send(Done, WithOperation(QueriedJson, Operation));
			}
			else
			{
				Send(Done, Local(Operation, TEXT("ITEM_NOT_OWNED"), TEXT("purchase not found — already consumed, acknowledged or refunded")));
			}
		}];
	}

	/** consume and acknowledge */
	void Confirm(FString Operation, TSharedRef<FJsonObject> Args, FDone Done)
	{
		const bool bConsume = Operation == TEXT("consume");
		WithPurchaseData(Operation, PurchaseTokenArg(Args), ProductTypeArg(ObjectArg(Args, TEXT("purchase"))), Done, ^(ONEPurchaseData* Data)
		{
			void (^Confirmed)(ONEPurchaseResult*) = ^(ONEPurchaseResult* Result)
			{
				Send(Done, ToJson(Result));
			};
			if (bConsume)
			{
				[[ONESdk purchase] consume:Data callback:Confirmed];
			}
			else
			{
				[[ONESdk purchase] acknowledge:Data callback:Confirmed];
			}
		});
	}

	/** Subscription management screen of the App Store. No purchase opens the subscription list */
	void LaunchManageSubscription(FString Operation, TSharedRef<FJsonObject> Args, FDone Done)
	{
		UIWindowScene* Scene = ActiveScene();
		if (Scene == nil)
		{
			Send(Done, Local(Operation, TEXT("ERROR"), TEXT("no window scene to show the subscription screen")));
			return;
		}
		[[ONESdk purchase] launchManageSubscriptionFrom:Scene subscription:FindPurchase(PurchaseTokenArg(Args))];
		Send(Done, Local(Operation, TEXT("OK"), FString()));
	}

	// =====================================================================
	// App Store extensions - storeExtensions is nil when the purchase module is not in the app
	// =====================================================================

	void AppStore(FString Name, TSharedRef<FJsonObject> Args, FDone Done)
	{
		id<ONEAppStoreExtensions> Extensions = AppStoreExtensions();
		if (Extensions == nil)
		{
			Send(Done, Local(Name, TEXT("DEVELOPER_ERROR"), TEXT("App Store extensions are not available")));
			return;
		}

		if (Name == TEXT("restorePurchases"))
		{
			[Extensions restorePurchasesWithCallback:^(ONEAppStoreResult* Result)
			{
				Send(Done, ToJson(Result));
			}];
		}
		else if (Name == TEXT("beginRefundRequest"))
		{
			WithPurchaseData(Name, PurchaseTokenArg(Args), ProductTypeArg(ObjectArg(Args, TEXT("purchase"))), Done, ^(ONEPurchaseData* Data)
			{
				UIWindowScene* Scene = ActiveScene();
				if (Scene == nil)
				{
					Send(Done, Local(Name, TEXT("ERROR"), TEXT("no window scene to show the refund sheet")));
					return;
				}
				[Extensions beginRefundRequestFor:Data in:Scene callback:^(ONEAppStoreResult* Result)
				{
					Send(Done, ToJson(Result));
				}];
			});
		}
		else if (Name == TEXT("storefront"))
		{
			// The storefront is a value, not a result: OK with the values in extra, or with nothing when it is unknown
			[Extensions storefrontWithCallback:^(ONEAppStoreStorefront* Storefront)
			{
				TSharedRef<FJsonObject> Json = Local(Name, TEXT("OK"), FString());
				TSharedRef<FJsonObject> Extra = MakeShared<FJsonObject>();
				Extra->SetStringField(TEXT("countryCode"), Storefront != nil ? ToFString(Storefront.countryCode) : FString());
				Extra->SetStringField(TEXT("storefrontId"), Storefront != nil ? ToFString(Storefront.storefrontId) : FString());
				Json->SetObjectField(TEXT("extra"), Extra);
				Send(Done, Json);
			}];
		}
		else if (Name == TEXT("presentOfferCodeRedeemSheet"))
		{
			UIWindowScene* Scene = ActiveScene();
			if (Scene == nil)
			{
				Send(Done, Local(Name, TEXT("ERROR"), TEXT("no window scene to show the offer code sheet")));
				return;
			}
			[Extensions presentOfferCodeRedeemSheetIn:Scene callback:^(ONEAppStoreResult* Result)
			{
				Send(Done, ToJson(Result));
			}];
		}
		else
		{
			Send(Done, Local(Name, TEXT("FEATURE_NOT_SUPPORTED"), TEXT("unknown App Store extension: ") + Name));
		}
	}

	/** Registers (or removes) the promoted purchase listener. ONEsdk hands over the products that arrived before it right away */
	void SetPromotedPurchaseListener(bool bEnabled)
	{
		id<ONEAppStoreExtensions> Extensions = AppStoreExtensions();
		if (Extensions == nil)
		{
			return;
		}
		static OneSdkUnrealPromotedPurchaseListener* Listener = [[OneSdkUnrealPromotedPurchaseListener alloc] init];
		[Extensions setPromotedPurchaseListener:(bEnabled ? Listener : nil)];
	}

	const TCHAR* BoolText(bool bValue)
	{
		return bValue ? TEXT("true") : TEXT("false");
	}

	/** Holds the configure that is still waiting on the main queue */
	dispatch_group_t ConfigureGroup()
	{
		static dispatch_group_t Group = dispatch_group_create();
		return Group;
	}

	/**
	 * Value reads run on the caller's thread, and configure runs on the main queue. A read right after configure (app start)
	 * would see ONEsdk before it is set up and get nothing, so it waits for the pending configure - briefly, never forever.
	 */
	void WaitForPendingConfigure()
	{
		if (![NSThread isMainThread])
		{
			dispatch_group_wait(ConfigureGroup(), dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));
		}
	}

	/** Value reads and settings of the App Store extension. Empty when the value is not available */
	FString AppStoreSync(const FString& Name, const TSharedRef<FJsonObject>& Args)
	{
		if (Name == TEXT("setPromotedPurchaseListener"))
		{
			bool bEnabled = false;
			Args->TryGetBoolField(TEXT("enabled"), bEnabled);
			// On the main queue like every request, so it runs after configure
			dispatch_async(dispatch_get_main_queue(), ^
			{
				SetPromotedPurchaseListener(bEnabled);
			});
			return FString();
		}

		WaitForPendingConfigure();
		id<ONEAppStoreExtensions> Extensions = AppStoreExtensions();
		if (Extensions == nil)
		{
			return FString();
		}
		if (Name == TEXT("canMakePayments"))
		{
			return BoolText(Extensions.canMakePayments);
		}
		if (Name == TEXT("isPromotedPurchaseSupported"))
		{
			return BoolText(Extensions.isPromotedPurchaseSupported);
		}
		if (Name == TEXT("isFamilyShareable"))
		{
			// Answers for products the store returned in this run (kept by product ID)
			ONEProductDetails* Product = FindProduct(StringArg(Args, TEXT("productId")));
			return BoolText(Product != nil && [Extensions isFamilyShareable:Product]);
		}

		// The rest reads from the kept PurchaseData
		ONEPurchaseData* Data = FindPurchase(PurchaseTokenArg(Args));
		if (Data == nil)
		{
			return FString();
		}
		if (Name == TEXT("appAccountToken"))
		{
			return ToFString([[Extensions appAccountTokenOf:Data] UUIDString]);
		}
		if (Name == TEXT("expirationTime"))
		{
			// ms since the Unix epoch, as purchaseTime
			NSDate* Expiration = [Extensions expirationDateOf:Data];
			return Expiration != nil ? FString::Printf(TEXT("%lld"), static_cast<int64>([Expiration timeIntervalSince1970] * 1000.0)) : FString();
		}
		UE_LOG(LogOneSdk, Error, TEXT("unknown App Store extension: %s"), *Name);
		return FString();
	}

	void Dispatch(FString Operation, TSharedRef<FJsonObject> Args, FDone Done)
	{
		if (Operation == TEXT("connect"))
		{
			[[ONESdk purchase] connectWithCallback:^(ONEPurchaseResult* Result)
			{
				Send(Done, ToJson(Result));
			}];
		}
		else if (Operation == TEXT("disconnect"))
		{
			[[ONESdk purchase] disconnect];
		}
		else if (Operation == TEXT("queryProductDetails"))
		{
			QueryProductDetails(Args, Done);
		}
		else if (Operation == TEXT("purchase"))
		{
			Purchase(Args, Done);
		}
		else if (Operation == TEXT("consume") || Operation == TEXT("acknowledge"))
		{
			Confirm(Operation, Args, Done);
		}
		else if (Operation == TEXT("queryPurchases"))
		{
			[[ONESdk purchase] queryPurchases:ProductTypeArg(Args) callback:^(ONEPurchasesResult* Result)
			{
				Send(Done, ToJson(Result));
			}];
		}
		else if (Operation == TEXT("launchManageSubscription"))
		{
			LaunchManageSubscription(Operation, Args, Done);
		}
		else if (Operation.StartsWith(TEXT("appstore:")))
		{
			AppStore(Operation.RightChop(9), Args, Done);
		}
		else if (Operation.StartsWith(TEXT("onestore:")) || Operation.StartsWith(TEXT("playstore:")))
		{
			Send(Done, Local(Operation, TEXT("DEVELOPER_ERROR"), TEXT("ONE store and Google Play extensions are not available on iOS — the store is the App Store")));
		}
		else
		{
			Send(Done, Local(Operation, TEXT("DEVELOPER_ERROR"), TEXT("unknown operation: ") + Operation));
		}
	}

	/** Once before the first request - debug log, OneSdk.configure and the purchase update listener. The App Store takes no public key */
	void Configure(bool bDebugLog)
	{
		[ONESdk setDebugLog:bDebugLog];
		[ONESdk configure];

		static OneSdkUnrealPurchasesListener* Listener = [[OneSdkUnrealPurchasesListener alloc] init];
		ONEPurchaseConfig* Config = [[[ONEPurchaseConfig alloc] initWithPublicKey:nil purchasesUpdatedListener:Listener] autorelease];
		[[ONESdk purchase] configure:Config];
	}

	void PurchasesUpdated(ONEPurchasesResult* Result)
	{
		OneSdkBridge::NotifyPurchasesUpdated(ToJson(Result));
	}

	/** ToJson keeps the product, so the app can pass it straight to purchase */
	void PromotedPurchaseArrived(ONEProductDetails* Product)
	{
		OneSdkBridge::NotifyPromotedPurchase(ToJson(Product));
	}
}

	// =====================================================================
	// Entry points
	// =====================================================================

	void Invoke(const FString& Operation, const TSharedRef<FJsonObject>& Args, FDone Done)
	{
		// Copies for the block - it runs after this function returns
		const FString OperationCopy = Operation;
		const TSharedRef<FJsonObject> ArgsCopy = Args;
		dispatch_async(dispatch_get_main_queue(), ^
		{
			Dispatch(OperationCopy, ArgsCopy, Done);
		});
	}

	FString InvokeSync(const FString& Operation, const TSharedRef<FJsonObject>& Args)
	{
		@autoreleasepool
		{
			if (Operation == TEXT("configure"))
			{
				bool bDebugLog = false;
				Args->TryGetBoolField(TEXT("debugLog"), bDebugLog);
				if ([NSThread isMainThread])
				{
					Configure(bDebugLog);
					return FString();
				}
				// On the main queue like every request, so it is applied before the requests that follow.
				// Value reads wait for it through the group (WaitForPendingConfigure)
				dispatch_group_enter(ConfigureGroup());
				dispatch_async(dispatch_get_main_queue(), ^
				{
					Configure(bDebugLog);
					dispatch_group_leave(ConfigureGroup());
				});
				return FString();
			}
			if (Operation == TEXT("setDebugLog"))
			{
				bool bEnabled = false;
				Args->TryGetBoolField(TEXT("enabled"), bEnabled);
				dispatch_async(dispatch_get_main_queue(), ^
				{
					[ONESdk setDebugLog:bEnabled];
				});
				return FString();
			}
			if (Operation == TEXT("activeStore"))
			{
				return AppStoreId;
			}
			if (Operation == TEXT("sdkVersion"))
			{
				// The SDK version ("1.0.1"), not the build tag. BUILD_INFO.json next to the frameworks has both
				return ToFString([ONESdk sdkVersion]);
			}
			if (Operation == TEXT("sdkFlavor"))
			{
				return ToFString([ONESdk buildFlavor]);
			}
			if (Operation.StartsWith(TEXT("appstore:")))
			{
				return AppStoreSync(Operation.RightChop(9), Args);
			}
			// storeType (the installer store) and the Google Play values are Android only
			return FString();
		}
	}
}

@implementation OneSdkUnrealPurchasesListener

- (void)purchasesDidUpdate:(ONEPurchasesResult*)result
{
	OneSdkBridgeIOS::PurchasesUpdated(result);
}

@end

@implementation OneSdkUnrealPromotedPurchaseListener

- (void)promotedPurchaseDidArrive:(ONEProductDetails*)product
{
	OneSdkBridgeIOS::PromotedPurchaseArrived(product);
}

@end

#endif

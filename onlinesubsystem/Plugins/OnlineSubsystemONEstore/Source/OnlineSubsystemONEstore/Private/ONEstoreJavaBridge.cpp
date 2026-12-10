// Copyright One store Co., Ltd.

#include "ONEstoreJavaBridge.h"
#include "OnlineJniONEstoreStoreHelper.h"
#include "OnlineJniONEstoreLicenseHelper.h"
#include "OnlineSubsystemONEstore.h"
#include "OnlineStoreONEstore.h"
#include "OnlinePurchaseONEstore.h"
#include "OnlineSubsystem.h"
#include "Misc/ScopeLock.h"

#if USE_ANDROID_JNI
#include "Android/AndroidJavaEnv.h"
#endif

FONEstoreJavaBridge& FONEstoreJavaBridge::Get()
{
	static FONEstoreJavaBridge Instance;
	return Instance;
}

void FONEstoreJavaBridge::SetDispatchTarget(FOnlineSubsystemONEstore* InTarget)
{
	FScopeLock Lock(&TargetLock);
	Target = InTarget;
}

void FONEstoreJavaBridge::ClearDispatchTarget()
{
	FScopeLock Lock(&TargetLock);
	Target = nullptr;
}

void FONEstoreJavaBridge::Dispatch(TFunction<void(FOnlineSubsystemONEstore&)>&& Work)
{
	FScopeLock Lock(&TargetLock);
	if (Target == nullptr)
	{
		UE_LOG_ONLINE(Verbose, TEXT("ONEstore: dropping Java callback, subsystem is not running"));
		return;
	}
	FOnlineSubsystemONEstore* LocalTarget = Target;
	LocalTarget->ExecuteNextTick([LocalTarget, Work = MoveTemp(Work)]()
	{
		Work(*LocalTarget);
	});
}

#if USE_ANDROID_JNI

using namespace UE::Jni;

namespace
{
	inline JNIEnv* GetEnv()
	{
		return UE::Jni::Env;
	}

	inline Java::Lang::TClass<FONEstoreStoreHelper>* HelperClass()
	{
		return UE::Jni::Class<FONEstoreStoreHelper>;
	}

	inline Java::Lang::TClass<FONEstoreLicenseHelper>* LicenseClass()
	{
		return UE::Jni::Class<FONEstoreLicenseHelper>;
	}

	inline bool FinishCall()
	{
		return !AndroidJavaEnv::CheckJavaException();
	}

	// ---------------------------------------------------------------- JNI array readers (JNI thread)

	TArray<FString> ReadStrings(JNIEnv* Env, jobjectArray Array)
	{
		return Array ? FJavaHelper::ObjectArrayToFStringTArray(Env, Array) : TArray<FString>();
	}

	TArray<int32> ReadInts(JNIEnv* Env, jintArray Array)
	{
		TArray<int32> Result;
		if (Array)
		{
			const jsize Num = Env->GetArrayLength(Array);
			if (jint* Elements = Env->GetIntArrayElements(Array, nullptr))
			{
				Result.Append(reinterpret_cast<const int32*>(Elements), Num);
				Env->ReleaseIntArrayElements(Array, Elements, JNI_ABORT);
			}
		}
		return Result;
	}

	TArray<int64> ReadLongs(JNIEnv* Env, jlongArray Array)
	{
		TArray<int64> Result;
		if (Array)
		{
			const jsize Num = Env->GetArrayLength(Array);
			if (jlong* Elements = Env->GetLongArrayElements(Array, nullptr))
			{
				Result.Append(reinterpret_cast<const int64*>(Elements), Num);
				Env->ReleaseLongArrayElements(Array, Elements, JNI_ABORT);
			}
		}
		return Result;
	}

	TArray<bool> ReadBools(JNIEnv* Env, jbooleanArray Array)
	{
		TArray<bool> Result;
		if (Array)
		{
			const jsize Num = Env->GetArrayLength(Array);
			if (jboolean* Elements = Env->GetBooleanArrayElements(Array, nullptr))
			{
				Result.Reserve(Num);
				for (jsize Idx = 0; Idx < Num; ++Idx)
				{
					Result.Add(Elements[Idx] != JNI_FALSE);
				}
				Env->ReleaseBooleanArrayElements(Array, Elements, JNI_ABORT);
			}
		}
		return Result;
	}

	TArray<FONEstoreTransactionData> ReadTransactions(JNIEnv* Env,
		Java::Lang::TArray<jstring>* ProductIds, Java::Lang::TArray<jint>* ProductTypes, Java::Lang::TArray<jint>* PurchaseStates,
		Java::Lang::TArray<jstring>* PurchaseTokens, Java::Lang::TArray<jstring>* OrderIds, Java::Lang::TArray<jboolean>* Acknowledged,
		Java::Lang::TArray<jint>* RecurringStates, Java::Lang::TArray<jint>* Quantities, Java::Lang::TArray<jlong>* PurchaseTimes,
		Java::Lang::TArray<jstring>* DeveloperPayloads, Java::Lang::TArray<jstring>* OriginalJsonBase64, Java::Lang::TArray<jstring>* Signatures)
	{
		const TArray<FString> Ids = ReadStrings(Env, ProductIds);
		const TArray<int32> Types = ReadInts(Env, ProductTypes);
		const TArray<int32> States = ReadInts(Env, PurchaseStates);
		const TArray<FString> Tokens = ReadStrings(Env, PurchaseTokens);
		const TArray<FString> Orders = ReadStrings(Env, OrderIds);
		const TArray<bool> Acked = ReadBools(Env, Acknowledged);
		const TArray<int32> Recurring = ReadInts(Env, RecurringStates);
		const TArray<int32> Quantity = ReadInts(Env, Quantities);
		const TArray<int64> Times = ReadLongs(Env, PurchaseTimes);
		const TArray<FString> Payloads = ReadStrings(Env, DeveloperPayloads);
		const TArray<FString> Jsons = ReadStrings(Env, OriginalJsonBase64);
		const TArray<FString> Sigs = ReadStrings(Env, Signatures);

		const int32 Num = Ids.Num();
		ensureMsgf(Types.Num() == Num && States.Num() == Num && Tokens.Num() == Num && Orders.Num() == Num && Acked.Num() == Num
			&& Recurring.Num() == Num && Quantity.Num() == Num && Times.Num() == Num && Payloads.Num() == Num && Jsons.Num() == Num && Sigs.Num() == Num,
			TEXT("ONEstore: purchase arrays have mismatched lengths"));

		TArray<FONEstoreTransactionData> Result;
		Result.Reserve(Num);
		for (int32 Idx = 0; Idx < Num; ++Idx)
		{
			FONEstoreTransactionData& Tx = Result.AddDefaulted_GetRef();
			Tx.ProductId = Ids[Idx];
			Tx.Type = ONEstore::ProductTypeFromInt(Types.IsValidIndex(Idx) ? Types[Idx] : 0);
			// PurchaseData.PurchaseState: 0 PURCHASED, 1 CANCEL, 2 REFUND. A missing or undefined value is Unspecified.
			const int32 RawState = States.IsValidIndex(Idx) ? States[Idx] : -1;
			Tx.PurchaseState = (RawState >= 0 && RawState <= 2) ? static_cast<EONEstorePurchaseState>(RawState) : EONEstorePurchaseState::Unspecified;
			Tx.PurchaseToken = Tokens.IsValidIndex(Idx) ? Tokens[Idx] : FString();
			Tx.OrderId = Orders.IsValidIndex(Idx) ? Orders[Idx] : FString();
			Tx.bAcknowledged = Acked.IsValidIndex(Idx) ? Acked[Idx] : false;
			Tx.RecurringState = Recurring.IsValidIndex(Idx) ? Recurring[Idx] : -1;
			Tx.Quantity = Quantity.IsValidIndex(Idx) ? FMath::Max(1, Quantity[Idx]) : 1;
			Tx.PurchaseTimeMs = Times.IsValidIndex(Idx) ? Times[Idx] : 0;
			Tx.DeveloperPayload = Payloads.IsValidIndex(Idx) ? Payloads[Idx] : FString();
			Tx.OriginalJsonBase64 = Jsons.IsValidIndex(Idx) ? Jsons[Idx] : FString();
			Tx.Signature = Sigs.IsValidIndex(Idx) ? Sigs[Idx] : FString();
		}
		return Result;
	}
}

// -------------------------------------------------------------------- Init / C++ -> Java

bool FONEstoreJavaBridge::Init()
{
	bAvailable = false;

	if (HelperClass() == nullptr)
	{
		UE_LOG_ONLINE(Error, TEXT("ONEstore: Java class com/epicgames/unreal/ONEstoreStoreHelper was not found. Is the UPL applied and [OnlineSubsystemONEstore] bEnabled=true (Apply Store > ONE store)?"));
		return false;
	}

	bool bAllBound = true;
	for (const FMember& Member : FONEstoreStoreHelper::Members)
	{
		if (Member.MethodId == nullptr || *Member.MethodId == nullptr)
		{
			UE_LOG_ONLINE(Error, TEXT("ONEstore: Java method %s%s is not bound. Java and C++ signatures are out of sync."),
				StringCast<TCHAR>(Member.Name).Get(), StringCast<TCHAR>(Member.Signature).Get());
			bAllBound = false;
		}
	}

	bAvailable = bAllBound;
	return bAvailable;
}

bool FONEstoreJavaBridge::Initialize(const FString& LicenseKey, int32 AndroidLogPriority, bool bIncludeAutoProducts)
{
	if (!IsAvailable()) { return false; }
	JNIEnv* Env = GetEnv();
	FScopedJavaObject<jstring> JKey = FJavaHelper::ToJavaString(Env, LicenseKey);
	FONEstoreStoreHelper::initialize(HelperClass(), *JKey, static_cast<jint>(AndroidLogPriority), bIncludeAutoProducts ? JNI_TRUE : JNI_FALSE);
	return FinishCall();
}

bool FONEstoreJavaBridge::StartConnection()
{
	if (!IsAvailable()) { return false; }
	FONEstoreStoreHelper::startConnection(HelperClass());
	return FinishCall();
}

bool FONEstoreJavaBridge::EndConnection()
{
	if (!IsAvailable()) { return false; }
	FONEstoreStoreHelper::endConnection(HelperClass());
	return FinishCall();
}

bool FONEstoreJavaBridge::IsReady()
{
	if (!IsAvailable()) { return false; }
	const jboolean bReady = FONEstoreStoreHelper::isReady(HelperClass());
	return FinishCall() && bReady != JNI_FALSE;
}

bool FONEstoreJavaBridge::QueryProductDetails(int32 RequestId, const TArray<FString>& ProductIds)
{
	if (!IsAvailable()) { return false; }
	JNIEnv* Env = GetEnv();
	TArray<FStringView> Views;
	Views.Reserve(ProductIds.Num());
	for (const FString& Id : ProductIds)
	{
		Views.Emplace(Id);
	}
	FScopedJavaObject<jobjectArray> JIds = FJavaHelper::ToJavaStringArray(Env, Views);
	FONEstoreStoreHelper::queryProductDetails(HelperClass(), static_cast<jint>(RequestId), static_cast<Java::Lang::TArray<jstring>*>(*JIds));
	return FinishCall();
}

bool FONEstoreJavaBridge::LaunchPurchaseFlow(const FONEstorePurchaseFlowParams& Params)
{
	if (!IsAvailable()) { return false; }
	JNIEnv* Env = GetEnv();
	FScopedJavaObject<jstring> JProductId = FJavaHelper::ToJavaString(Env, Params.ProductId);
	FScopedJavaObject<jstring> JPayload = FJavaHelper::ToJavaString(Env, Params.DeveloperPayload);
	FScopedJavaObject<jstring> JProductName = FJavaHelper::ToJavaString(Env, Params.ProductName);
	FScopedJavaObject<jstring> JGameUserId = FJavaHelper::ToJavaString(Env, Params.GameUserId);
	FScopedJavaObject<jstring> JOldToken = FJavaHelper::ToJavaString(Env, Params.OldPurchaseToken);
	FONEstoreStoreHelper::launchPurchaseFlow(HelperClass(),
		*JProductId,
		static_cast<jint>(Params.TypeHint),
		static_cast<jint>(Params.Quantity),
		*JPayload,
		*JProductName,
		*JGameUserId,
		Params.bPromotionApplicable ? JNI_TRUE : JNI_FALSE,
		*JOldToken,
		static_cast<jint>(Params.ProrationMode));
	return FinishCall();
}

bool FONEstoreJavaBridge::QueryPurchases(int32 RequestId)
{
	if (!IsAvailable()) { return false; }
	FONEstoreStoreHelper::queryPurchases(HelperClass(), static_cast<jint>(RequestId));
	return FinishCall();
}

bool FONEstoreJavaBridge::FinalizePurchase(const FString& PurchaseToken, EONEstoreProductType TypeHint)
{
	if (!IsAvailable()) { return false; }
	JNIEnv* Env = GetEnv();
	FScopedJavaObject<jstring> JToken = FJavaHelper::ToJavaString(Env, PurchaseToken);
	FONEstoreStoreHelper::finalizePurchase(HelperClass(), *JToken, static_cast<jint>(TypeHint));
	return FinishCall();
}

bool FONEstoreJavaBridge::ManageRecurringProduct(int32 RequestId, const FString& PurchaseToken, EONEstoreRecurringAction Action)
{
	if (!IsAvailable()) { return false; }
	JNIEnv* Env = GetEnv();
	FScopedJavaObject<jstring> JToken = FJavaHelper::ToJavaString(Env, PurchaseToken);
	FONEstoreStoreHelper::manageRecurringProduct(HelperClass(), static_cast<jint>(RequestId), *JToken, static_cast<jint>(Action));
	return FinishCall();
}

bool FONEstoreJavaBridge::LaunchManageSubscription(const FString& PurchaseToken)
{
	if (!IsAvailable()) { return false; }
	JNIEnv* Env = GetEnv();
	FScopedJavaObject<jstring> JToken = FJavaHelper::ToJavaString(Env, PurchaseToken);
	FONEstoreStoreHelper::launchManageSubscription(HelperClass(), *JToken);
	return FinishCall();
}

bool FONEstoreJavaBridge::GetStoreInfo(int32 RequestId)
{
	if (!IsAvailable()) { return false; }
	FONEstoreStoreHelper::getStoreInfo(HelperClass(), static_cast<jint>(RequestId));
	return FinishCall();
}

bool FONEstoreJavaBridge::LaunchLoginFlow(int32 RequestId)
{
	if (!IsAvailable()) { return false; }
	FONEstoreStoreHelper::launchLoginFlow(HelperClass(), static_cast<jint>(RequestId));
	return FinishCall();
}

bool FONEstoreJavaBridge::LaunchUpdateOrInstall(int32 RequestId)
{
	if (!IsAvailable()) { return false; }
	FONEstoreStoreHelper::launchUpdateOrInstall(HelperClass(), static_cast<jint>(RequestId));
	return FinishCall();
}

int32 FONEstoreJavaBridge::GetStoreType()
{
	if (!IsAvailable()) { return 0; }
	const jint Type = FONEstoreStoreHelper::getStoreType(HelperClass());
	return FinishCall() ? static_cast<int32>(Type) : 0;
}

bool FONEstoreJavaBridge::SetLogLevel(int32 AndroidLogPriority)
{
	if (!IsAvailable()) { return false; }
	FONEstoreStoreHelper::setLogLevel(HelperClass(), static_cast<jint>(AndroidLogPriority));
	return FinishCall();
}

// -------------------------------------------------------------------- App License Checker

bool FONEstoreJavaBridge::InitLicense()
{
	bLicenseAvailable = false;
	if (LicenseClass() == nullptr)
	{
		UE_LOG_ONLINE(Warning, TEXT("ONEstore: Java class com/epicgames/unreal/ONEstoreLicenseHelper was not found. Package with bEnableAppLicenseCheck=true to use the app license check."));
		return false;
	}

	bool bAllBound = true;
	for (const FMember& Member : FONEstoreLicenseHelper::Members)
	{
		if (Member.MethodId == nullptr || *Member.MethodId == nullptr)
		{
			UE_LOG_ONLINE(Error, TEXT("ONEstore: Java method %s%s is not bound. ONEstoreLicenseHelper.java and C++ signatures are out of sync."),
				StringCast<TCHAR>(Member.Name).Get(), StringCast<TCHAR>(Member.Signature).Get());
			bAllBound = false;
		}
	}
	bLicenseAvailable = bAllBound;
	return bLicenseAvailable;
}

bool FONEstoreJavaBridge::InitializeLicense(const FString& LicenseKey)
{
	if (!IsLicenseAvailable()) { return false; }
	JNIEnv* Env = GetEnv();
	FScopedJavaObject<jstring> JKey = FJavaHelper::ToJavaString(Env, LicenseKey);
	FONEstoreLicenseHelper::initialize(LicenseClass(), *JKey);
	return FinishCall();
}

bool FONEstoreJavaBridge::QueryLicense(int32 RequestId, bool bStrict)
{
	if (!IsLicenseAvailable()) { return false; }
	FONEstoreLicenseHelper::queryLicense(LicenseClass(), static_cast<jint>(RequestId), bStrict ? JNI_TRUE : JNI_FALSE);
	return FinishCall();
}

bool FONEstoreJavaBridge::DestroyLicenseChecker()
{
	if (!IsLicenseAvailable()) { return false; }
	FONEstoreLicenseHelper::destroy(LicenseClass());
	return FinishCall();
}

// -------------------------------------------------------------------- Java -> C++ (JNI thread)

void JNICALL FONEstoreStoreHelper::nativeSetupFinished(JNIEnv* Env, jclass, jint Code, jstring Message)
{
	const int32 LocalCode = static_cast<int32>(Code);
	FString LocalMessage = FJavaHelper::FStringFromParam(Env, Message);
	UE_LOG_ONLINE(Log, TEXT("ONEstore: onSetupFinished %s %s"), *ONEstore::DescribeResponseCode(LocalCode), *LocalMessage);

	FONEstoreJavaBridge::Get().Dispatch([LocalCode, LocalMessage](FOnlineSubsystemONEstore& Subsystem)
	{
		Subsystem.HandleSetupFinished(LocalCode, LocalMessage);
	});
}

void JNICALL FONEstoreStoreHelper::nativeServiceDisconnected(JNIEnv*, jclass)
{
	UE_LOG_ONLINE(Log, TEXT("ONEstore: onServiceDisconnected"));
	FONEstoreJavaBridge::Get().Dispatch([](FOnlineSubsystemONEstore& Subsystem)
	{
		Subsystem.HandleServiceDisconnected();
	});
}

void JNICALL FONEstoreStoreHelper::nativeProductDetailsResponse(JNIEnv* Env, jclass, jint RequestId, jint Code, jstring Message,
	Java::Lang::TArray<jstring>* ProductIds, Java::Lang::TArray<jint>* ProductTypes, Java::Lang::TArray<jstring>* Titles,
	Java::Lang::TArray<jstring>* PriceTexts, Java::Lang::TArray<jlong>* PriceMicros, Java::Lang::TArray<jstring>* CurrencyCodes,
	Java::Lang::TArray<jstring>* OriginalJsons)
{
	const int32 LocalRequestId = static_cast<int32>(RequestId);
	const int32 LocalCode = static_cast<int32>(Code);
	FString LocalMessage = FJavaHelper::FStringFromParam(Env, Message);

	TArray<FONEstoreProductData> Products;
	if (ONEstore::IsSuccess(LocalCode))
	{
		const TArray<FString> Ids = ReadStrings(Env, ProductIds);
		const TArray<int32> Types = ReadInts(Env, ProductTypes);
		const TArray<FString> TitleStrs = ReadStrings(Env, Titles);
		const TArray<FString> Prices = ReadStrings(Env, PriceTexts);
		const TArray<int64> Micros = ReadLongs(Env, PriceMicros);
		const TArray<FString> Currencies = ReadStrings(Env, CurrencyCodes);
		const TArray<FString> Jsons = ReadStrings(Env, OriginalJsons);

		const int32 Num = Ids.Num();
		ensureMsgf(Types.Num() == Num && TitleStrs.Num() == Num && Prices.Num() == Num && Micros.Num() == Num && Currencies.Num() == Num && Jsons.Num() == Num,
			TEXT("ONEstore: product arrays have mismatched lengths"));

		Products.Reserve(Num);
		for (int32 Idx = 0; Idx < Num; ++Idx)
		{
			FONEstoreProductData& Product = Products.AddDefaulted_GetRef();
			Product.ProductId = Ids[Idx];
			Product.Type = ONEstore::ProductTypeFromInt(Types.IsValidIndex(Idx) ? Types[Idx] : 0);
			Product.Title = TitleStrs.IsValidIndex(Idx) ? TitleStrs[Idx] : FString();
			Product.PriceText = Prices.IsValidIndex(Idx) ? Prices[Idx] : FString();
			Product.PriceAmountMicros = Micros.IsValidIndex(Idx) ? Micros[Idx] : 0;
			Product.CurrencyCode = Currencies.IsValidIndex(Idx) ? Currencies[Idx] : FString();
			Product.OriginalJson = Jsons.IsValidIndex(Idx) ? Jsons[Idx] : FString();
		}
	}

	UE_LOG_ONLINE(Verbose, TEXT("ONEstore: productDetails req=%d %s products=%d"), LocalRequestId, *ONEstore::DescribeResponseCode(LocalCode), Products.Num());

	FONEstoreJavaBridge::Get().Dispatch([LocalRequestId, LocalCode, LocalMessage, Products = MoveTemp(Products)](FOnlineSubsystemONEstore& Subsystem)
	{
		if (FOnlineStoreONEstoreV2Ptr Store = Subsystem.GetStoreONEstore())
		{
			Store->HandleProductDetailsResponse(LocalRequestId, LocalCode, LocalMessage, Products);
		}
	});
}

void JNICALL FONEstoreStoreHelper::nativePurchasesUpdated(JNIEnv* Env, jclass, jint Code, jstring Message,
	Java::Lang::TArray<jstring>* ProductIds, Java::Lang::TArray<jint>* ProductTypes, Java::Lang::TArray<jint>* PurchaseStates,
	Java::Lang::TArray<jstring>* PurchaseTokens, Java::Lang::TArray<jstring>* OrderIds, Java::Lang::TArray<jboolean>* Acknowledged,
	Java::Lang::TArray<jint>* RecurringStates, Java::Lang::TArray<jint>* Quantities, Java::Lang::TArray<jlong>* PurchaseTimes,
	Java::Lang::TArray<jstring>* DeveloperPayloads, Java::Lang::TArray<jstring>* OriginalJsonBase64, Java::Lang::TArray<jstring>* Signatures)
{
	const int32 LocalCode = static_cast<int32>(Code);
	FString LocalMessage = FJavaHelper::FStringFromParam(Env, Message);
	TArray<FONEstoreTransactionData> Transactions = ReadTransactions(Env, ProductIds, ProductTypes, PurchaseStates, PurchaseTokens, OrderIds,
		Acknowledged, RecurringStates, Quantities, PurchaseTimes, DeveloperPayloads, OriginalJsonBase64, Signatures);

	UE_LOG_ONLINE(Log, TEXT("ONEstore: purchasesUpdated %s count=%d"), *ONEstore::DescribeResponseCode(LocalCode), Transactions.Num());

	FONEstoreJavaBridge::Get().Dispatch([LocalCode, LocalMessage, Transactions = MoveTemp(Transactions)](FOnlineSubsystemONEstore& Subsystem)
	{
		if (FOnlinePurchaseONEstorePtr Purchase = Subsystem.GetPurchaseONEstore())
		{
			Purchase->HandlePurchasesUpdated(LocalCode, LocalMessage, Transactions);
		}
	});
}

void JNICALL FONEstoreStoreHelper::nativeQueryPurchasesResponse(JNIEnv* Env, jclass, jint RequestId, jint Code, jstring Message,
	Java::Lang::TArray<jstring>* ProductIds, Java::Lang::TArray<jint>* ProductTypes, Java::Lang::TArray<jint>* PurchaseStates,
	Java::Lang::TArray<jstring>* PurchaseTokens, Java::Lang::TArray<jstring>* OrderIds, Java::Lang::TArray<jboolean>* Acknowledged,
	Java::Lang::TArray<jint>* RecurringStates, Java::Lang::TArray<jint>* Quantities, Java::Lang::TArray<jlong>* PurchaseTimes,
	Java::Lang::TArray<jstring>* DeveloperPayloads, Java::Lang::TArray<jstring>* OriginalJsonBase64, Java::Lang::TArray<jstring>* Signatures)
{
	const int32 LocalRequestId = static_cast<int32>(RequestId);
	const int32 LocalCode = static_cast<int32>(Code);
	FString LocalMessage = FJavaHelper::FStringFromParam(Env, Message);
	TArray<FONEstoreTransactionData> Transactions;
	if (ONEstore::IsSuccess(LocalCode))
	{
		Transactions = ReadTransactions(Env, ProductIds, ProductTypes, PurchaseStates, PurchaseTokens, OrderIds,
			Acknowledged, RecurringStates, Quantities, PurchaseTimes, DeveloperPayloads, OriginalJsonBase64, Signatures);
	}

	UE_LOG_ONLINE(Log, TEXT("ONEstore: queryPurchases req=%d %s count=%d"), LocalRequestId, *ONEstore::DescribeResponseCode(LocalCode), Transactions.Num());

	FONEstoreJavaBridge::Get().Dispatch([LocalRequestId, LocalCode, LocalMessage, Transactions = MoveTemp(Transactions)](FOnlineSubsystemONEstore& Subsystem)
	{
		if (FOnlinePurchaseONEstorePtr Purchase = Subsystem.GetPurchaseONEstore())
		{
			Purchase->HandleQueryPurchasesResponse(LocalRequestId, LocalCode, LocalMessage, Transactions);
		}
	});
}

void JNICALL FONEstoreStoreHelper::nativeFinalizeResponse(JNIEnv* Env, jclass, jint Kind, jint Code, jstring Message, jstring PurchaseToken)
{
	const EONEstoreFinalizeKind LocalKind = static_cast<EONEstoreFinalizeKind>(FMath::Clamp(static_cast<int32>(Kind), 0, 2));
	const int32 LocalCode = static_cast<int32>(Code);
	FString LocalMessage = FJavaHelper::FStringFromParam(Env, Message);
	FString LocalToken = FJavaHelper::FStringFromParam(Env, PurchaseToken);

	UE_LOG_ONLINE(Log, TEXT("ONEstore: finalize kind=%d %s token=%s"), static_cast<int32>(LocalKind), *ONEstore::DescribeResponseCode(LocalCode), *LocalToken);

	FONEstoreJavaBridge::Get().Dispatch([LocalKind, LocalCode, LocalMessage, LocalToken](FOnlineSubsystemONEstore& Subsystem)
	{
		if (FOnlinePurchaseONEstorePtr Purchase = Subsystem.GetPurchaseONEstore())
		{
			Purchase->HandleFinalizeResponse(LocalKind, LocalCode, LocalMessage, LocalToken);
		}
	});
}

void JNICALL FONEstoreStoreHelper::nativeRecurringResponse(JNIEnv* Env, jclass, jint RequestId, jint Code, jstring Message, jstring PurchaseToken, jint Action)
{
	const int32 LocalRequestId = static_cast<int32>(RequestId);
	const int32 LocalCode = static_cast<int32>(Code);
	FString LocalMessage = FJavaHelper::FStringFromParam(Env, Message);
	FString LocalToken = FJavaHelper::FStringFromParam(Env, PurchaseToken);
	const EONEstoreRecurringAction LocalAction = Action == 0 ? EONEstoreRecurringAction::Cancel : EONEstoreRecurringAction::Reactivate;

	FONEstoreJavaBridge::Get().Dispatch([LocalRequestId, LocalCode, LocalMessage, LocalToken, LocalAction](FOnlineSubsystemONEstore& Subsystem)
	{
		Subsystem.HandleRecurringResponse(LocalRequestId, LocalCode, LocalMessage, LocalToken, LocalAction);
	});
}

void JNICALL FONEstoreStoreHelper::nativeStoreInfoResponse(JNIEnv* Env, jclass, jint RequestId, jint Code, jstring Message, jstring StoreCode)
{
	const int32 LocalRequestId = static_cast<int32>(RequestId);
	const int32 LocalCode = static_cast<int32>(Code);
	FString LocalMessage = FJavaHelper::FStringFromParam(Env, Message);
	FString LocalStoreCode = FJavaHelper::FStringFromParam(Env, StoreCode);

	FONEstoreJavaBridge::Get().Dispatch([LocalRequestId, LocalCode, LocalMessage, LocalStoreCode](FOnlineSubsystemONEstore& Subsystem)
	{
		Subsystem.HandleStoreInfoResponse(LocalRequestId, LocalCode, LocalMessage, LocalStoreCode);
	});
}

void JNICALL FONEstoreStoreHelper::nativeFlowResponse(JNIEnv* Env, jclass, jint FlowKind, jint RequestId, jint Code, jstring Message)
{
	const EONEstoreFlowKind LocalKind = FlowKind == 0 ? EONEstoreFlowKind::Login : EONEstoreFlowKind::Update;
	const int32 LocalRequestId = static_cast<int32>(RequestId);
	const int32 LocalCode = static_cast<int32>(Code);
	FString LocalMessage = FJavaHelper::FStringFromParam(Env, Message);

	UE_LOG_ONLINE(Log, TEXT("ONEstore: flow kind=%d req=%d %s"), static_cast<int32>(LocalKind), LocalRequestId, *ONEstore::DescribeResponseCode(LocalCode));

	FONEstoreJavaBridge::Get().Dispatch([LocalKind, LocalRequestId, LocalCode, LocalMessage](FOnlineSubsystemONEstore& Subsystem)
	{
		Subsystem.HandleFlowResponse(LocalKind, LocalRequestId, LocalCode, LocalMessage);
	});
}

void JNICALL FONEstoreLicenseHelper::nativeLicenseResult(JNIEnv* Env, jclass, jint RequestId, jint Status, jint ErrorCode, jstring License, jstring Signature, jstring Message, jstring PackageName)
{
	const int32 LocalRequestId = static_cast<int32>(RequestId);
	const int32 RawStatus = static_cast<int32>(Status);
	const EONEstoreLicenseStatus LocalStatus = (RawStatus >= 1 && RawStatus <= 3) ? static_cast<EONEstoreLicenseStatus>(RawStatus) : EONEstoreLicenseStatus::Error;
	const int32 LocalCode = static_cast<int32>(ErrorCode);
	FString LocalLicense = FJavaHelper::FStringFromParam(Env, License);
	FString LocalSignature = FJavaHelper::FStringFromParam(Env, Signature);
	FString LocalMessage = FJavaHelper::FStringFromParam(Env, Message);
	FString LocalPackage = FJavaHelper::FStringFromParam(Env, PackageName);

	UE_LOG_ONLINE(Log, TEXT("ONEstore: license result req=%d status=%d code=%d %s"), LocalRequestId, RawStatus, LocalCode, *LocalMessage);

	FONEstoreJavaBridge::Get().Dispatch([LocalRequestId, LocalStatus, LocalCode, LocalLicense, LocalSignature, LocalMessage, LocalPackage](FOnlineSubsystemONEstore& Subsystem)
	{
		Subsystem.HandleLicenseResult(LocalRequestId, LocalStatus, LocalCode, LocalLicense, LocalSignature, LocalMessage, LocalPackage);
	});
}

#else // !USE_ANDROID_JNI

bool FONEstoreJavaBridge::Init() { bAvailable = false; return false; }
bool FONEstoreJavaBridge::Initialize(const FString&, int32, bool) { return false; }
bool FONEstoreJavaBridge::StartConnection() { return false; }
bool FONEstoreJavaBridge::EndConnection() { return false; }
bool FONEstoreJavaBridge::IsReady() { return false; }
bool FONEstoreJavaBridge::QueryProductDetails(int32, const TArray<FString>&) { return false; }
bool FONEstoreJavaBridge::LaunchPurchaseFlow(const FONEstorePurchaseFlowParams&) { return false; }
bool FONEstoreJavaBridge::QueryPurchases(int32) { return false; }
bool FONEstoreJavaBridge::FinalizePurchase(const FString&, EONEstoreProductType) { return false; }
bool FONEstoreJavaBridge::ManageRecurringProduct(int32, const FString&, EONEstoreRecurringAction) { return false; }
bool FONEstoreJavaBridge::LaunchManageSubscription(const FString&) { return false; }
bool FONEstoreJavaBridge::GetStoreInfo(int32) { return false; }
bool FONEstoreJavaBridge::LaunchLoginFlow(int32) { return false; }
bool FONEstoreJavaBridge::LaunchUpdateOrInstall(int32) { return false; }
int32 FONEstoreJavaBridge::GetStoreType() { return 0; }
bool FONEstoreJavaBridge::SetLogLevel(int32) { return false; }
bool FONEstoreJavaBridge::InitLicense() { bLicenseAvailable = false; return false; }
bool FONEstoreJavaBridge::InitializeLicense(const FString&) { return false; }
bool FONEstoreJavaBridge::QueryLicense(int32, bool) { return false; }
bool FONEstoreJavaBridge::DestroyLicenseChecker() { return false; }

#endif // USE_ANDROID_JNI

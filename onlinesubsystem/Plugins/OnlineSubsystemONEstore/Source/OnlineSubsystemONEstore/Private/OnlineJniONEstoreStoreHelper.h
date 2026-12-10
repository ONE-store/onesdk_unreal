// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"

#if USE_ANDROID_JNI
#include "Android/AndroidJavaEnv.h"

namespace UE::Jni
{
	/**
	 * Typed JNI binding for com.epicgames.unreal.ONEstoreStoreHelper (both directions).
	 *
	 * - Each TMember<FONEstoreStoreHelper, Ret(Args...)> is a *static* Java method; the C++ member name IS the
	 *   Java method name (UE_JNI_MEMBER stringizes it) and the JNI signature is generated from the C++ types.
	 * - Each native* function is a *static native* on the Java side; the (JNIEnv*, jclass) prefix is skipped
	 *   when the signature is generated.
	 * - TInitialize registers everything at .so load time (FindClass + GetStaticMethodID + RegisterNatives).
	 *   bIsOptional lets the engine boot even if the Java class is missing; FONEstoreJavaBridge::Init()
	 *   verifies every method id before the subsystem is allowed to start.
	 *
	 * Keep in sync with ONEstoreStoreHelper.java.
	 */
	struct FONEstoreStoreHelper : Java::Lang::FObject
	{
		static constexpr bool bIsOptional = true;
		static constexpr FAnsiStringView ClassName = "com/epicgames/unreal/ONEstoreStoreHelper";

		// --------------------------------------------------------------- C++ -> Java (static methods)
		inline static TMember<FONEstoreStoreHelper, void (jstring, jint, jboolean)>                                             initialize;
		inline static TMember<FONEstoreStoreHelper, void ()>                                                                   startConnection;
		inline static TMember<FONEstoreStoreHelper, void ()>                                                                   endConnection;
		inline static TMember<FONEstoreStoreHelper, jboolean ()>                                                               isReady;
		inline static TMember<FONEstoreStoreHelper, void (jint, Java::Lang::TArray<jstring>*)>                                 queryProductDetails;
		inline static TMember<FONEstoreStoreHelper, void (jstring, jint, jint, jstring, jstring, jstring, jboolean, jstring, jint)> launchPurchaseFlow;
		inline static TMember<FONEstoreStoreHelper, void (jint)>                                                               queryPurchases;
		inline static TMember<FONEstoreStoreHelper, void (jstring, jint)>                                                      finalizePurchase;
		inline static TMember<FONEstoreStoreHelper, void (jint, jstring, jint)>                                                manageRecurringProduct;
		inline static TMember<FONEstoreStoreHelper, void (jstring)>                                                            launchManageSubscription;
		inline static TMember<FONEstoreStoreHelper, void (jint)>                                                               getStoreInfo;
		inline static TMember<FONEstoreStoreHelper, void (jint)>                                                               launchLoginFlow;
		inline static TMember<FONEstoreStoreHelper, void (jint)>                                                               launchUpdateOrInstall;
		inline static TMember<FONEstoreStoreHelper, jint ()>                                                                   getStoreType;
		inline static TMember<FONEstoreStoreHelper, void (jint)>                                                               setLogLevel;

		static constexpr FMember Members[]
		{
			UE_JNI_MEMBER(initialize),
			UE_JNI_MEMBER(startConnection),
			UE_JNI_MEMBER(endConnection),
			UE_JNI_MEMBER(isReady),
			UE_JNI_MEMBER(queryProductDetails),
			UE_JNI_MEMBER(launchPurchaseFlow),
			UE_JNI_MEMBER(queryPurchases),
			UE_JNI_MEMBER(finalizePurchase),
			UE_JNI_MEMBER(manageRecurringProduct),
			UE_JNI_MEMBER(launchManageSubscription),
			UE_JNI_MEMBER(getStoreInfo),
			UE_JNI_MEMBER(launchLoginFlow),
			UE_JNI_MEMBER(launchUpdateOrInstall),
			UE_JNI_MEMBER(getStoreType),
			UE_JNI_MEMBER(setLogLevel)
		};

		// --------------------------------------------------------------- Java -> C++ (static natives)
		static void JNICALL nativeSetupFinished(JNIEnv* Env, jclass Clazz, jint Code, jstring Message);
		static void JNICALL nativeServiceDisconnected(JNIEnv* Env, jclass Clazz);
		static void JNICALL nativeProductDetailsResponse(JNIEnv* Env, jclass Clazz, jint RequestId, jint Code, jstring Message,
			Java::Lang::TArray<jstring>* ProductIds, Java::Lang::TArray<jint>* ProductTypes, Java::Lang::TArray<jstring>* Titles,
			Java::Lang::TArray<jstring>* PriceTexts, Java::Lang::TArray<jlong>* PriceMicros, Java::Lang::TArray<jstring>* CurrencyCodes,
			Java::Lang::TArray<jstring>* OriginalJsons);
		static void JNICALL nativePurchasesUpdated(JNIEnv* Env, jclass Clazz, jint Code, jstring Message,
			Java::Lang::TArray<jstring>* ProductIds, Java::Lang::TArray<jint>* ProductTypes, Java::Lang::TArray<jint>* PurchaseStates,
			Java::Lang::TArray<jstring>* PurchaseTokens, Java::Lang::TArray<jstring>* OrderIds, Java::Lang::TArray<jboolean>* Acknowledged,
			Java::Lang::TArray<jint>* RecurringStates, Java::Lang::TArray<jint>* Quantities, Java::Lang::TArray<jlong>* PurchaseTimes,
			Java::Lang::TArray<jstring>* DeveloperPayloads, Java::Lang::TArray<jstring>* OriginalJsonBase64, Java::Lang::TArray<jstring>* Signatures);
		static void JNICALL nativeQueryPurchasesResponse(JNIEnv* Env, jclass Clazz, jint RequestId, jint Code, jstring Message,
			Java::Lang::TArray<jstring>* ProductIds, Java::Lang::TArray<jint>* ProductTypes, Java::Lang::TArray<jint>* PurchaseStates,
			Java::Lang::TArray<jstring>* PurchaseTokens, Java::Lang::TArray<jstring>* OrderIds, Java::Lang::TArray<jboolean>* Acknowledged,
			Java::Lang::TArray<jint>* RecurringStates, Java::Lang::TArray<jint>* Quantities, Java::Lang::TArray<jlong>* PurchaseTimes,
			Java::Lang::TArray<jstring>* DeveloperPayloads, Java::Lang::TArray<jstring>* OriginalJsonBase64, Java::Lang::TArray<jstring>* Signatures);
		static void JNICALL nativeFinalizeResponse(JNIEnv* Env, jclass Clazz, jint Kind, jint Code, jstring Message, jstring PurchaseToken);
		static void JNICALL nativeRecurringResponse(JNIEnv* Env, jclass Clazz, jint RequestId, jint Code, jstring Message, jstring PurchaseToken, jint Action);
		static void JNICALL nativeStoreInfoResponse(JNIEnv* Env, jclass Clazz, jint RequestId, jint Code, jstring Message, jstring StoreCode);
		static void JNICALL nativeFlowResponse(JNIEnv* Env, jclass Clazz, jint FlowKind, jint RequestId, jint Code, jstring Message);

		static constexpr FNativeMethod NativeMethods[]
		{
			UE_JNI_NATIVE_METHOD(nativeSetupFinished),
			UE_JNI_NATIVE_METHOD(nativeServiceDisconnected),
			UE_JNI_NATIVE_METHOD(nativeProductDetailsResponse),
			UE_JNI_NATIVE_METHOD(nativePurchasesUpdated),
			UE_JNI_NATIVE_METHOD(nativeQueryPurchasesResponse),
			UE_JNI_NATIVE_METHOD(nativeFinalizeResponse),
			UE_JNI_NATIVE_METHOD(nativeRecurringResponse),
			UE_JNI_NATIVE_METHOD(nativeStoreInfoResponse),
			UE_JNI_NATIVE_METHOD(nativeFlowResponse)
		};
	};

	template struct TInitialize<FONEstoreStoreHelper>;
}
#endif // USE_ANDROID_JNI

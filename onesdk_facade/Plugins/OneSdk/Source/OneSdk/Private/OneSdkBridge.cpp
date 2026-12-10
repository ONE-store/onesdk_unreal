// Copyright One store Co., Ltd.

#include "OneSdkBridge.h"
#include "OneSdkPurchase.h"
#include "OneSdkPurchaseJson.h"
#include "Async/Async.h"
#include "HAL/CriticalSection.h"
#include "Misc/ScopeLock.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

#if PLATFORM_ANDROID
#include "Android/AndroidJavaEnv.h"
#elif PLATFORM_IOS
#include "IOS/OneSdkBridgeIOS.h"
#endif

DEFINE_LOG_CATEGORY(LogOneSdk);

namespace OneSdkBridge
{
	static FCriticalSection PendingLock;
	static TMap<int64, FResultHandler> Pending;
	static int64 NextRequestId = 1;
	static std::atomic<bool> bConfigured{ false };

	static FString ToString(const TSharedRef<FJsonObject>& Json)
	{
		FString Out;
		TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer =
			TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out);
		FJsonSerializer::Serialize(Json, Writer);
		return Out;
	}

	static TSharedRef<FJsonObject> Parse(const FString& Text)
	{
		TSharedPtr<FJsonObject> Json;
		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
		if (!FJsonSerializer::Deserialize(Reader, Json) || !Json.IsValid())
		{
			UE_LOG(LogOneSdk, Error, TEXT("Bad result json from Java: %s"), *Text);
			Json = MakeShared<FJsonObject>();
			Json->SetStringField(TEXT("status"), TEXT("ERROR"));
			Json->SetNumberField(TEXT("storeCode"), -1);
			Json->SetStringField(TEXT("message"), TEXT("bad result json"));
		}
		return Json.ToSharedRef();
	}

	void CompleteLocally(const FString& Operation, const FString& Status, const FString& Message, FResultHandler Handler)
	{
		TSharedRef<FJsonObject> Json = MakeShared<FJsonObject>();
		Json->SetStringField(TEXT("status"), Status);
		Json->SetStringField(TEXT("store"), TEXT(""));
		Json->SetStringField(TEXT("operation"), Operation);
		Json->SetNumberField(TEXT("storeCode"), -1);
		Json->SetStringField(TEXT("storeCodeName"), Status);
		Json->SetStringField(TEXT("message"), Message);
		Json->SetStringField(TEXT("errorCode"), TEXT("ONESDK-") + Status);
		UE_LOG(LogOneSdk, Warning, TEXT("[purchase] %s failed: error=ONESDK-%s msg=\"%s\""), *Operation, *Status, *Message);

		// Not called on the same stack, so the caller can update its state before it receives the result
		AsyncTask(ENamedThreads::GameThread, [Handler = MoveTemp(Handler), Json]()
		{
			Handler(Json);
		});
	}

#if PLATFORM_ANDROID
	static jclass BridgeClass()
	{
		static jclass Cached = AndroidJavaEnv::FindJavaClassGlobalRef("com/onestorecorp/sdk/unreal/OneSdkBridge");
		return Cached;
	}

	static bool CallInvoke(const FString& Operation, const FString& Args, int64 RequestId)
	{
		JNIEnv* Env = AndroidJavaEnv::GetJavaEnv();
		jclass Class = BridgeClass();
		if (!Env || !Class)
		{
			return false;
		}
		static jmethodID Method = Env->GetStaticMethodID(Class, "invoke", "(Landroid/app/Activity;Ljava/lang/String;Ljava/lang/String;J)V");
		if (!Method)
		{
			return false;
		}
		auto JOperation = FJavaHelper::ToJavaString(Env, Operation);
		auto JArgs = FJavaHelper::ToJavaString(Env, Args);
		Env->CallStaticVoidMethod(Class, Method, AndroidJavaEnv::GetGameActivityThis(), *JOperation, *JArgs, static_cast<jlong>(RequestId));
		if (Env->ExceptionCheck())
		{
			Env->ExceptionDescribe();
			Env->ExceptionClear();
			return false;
		}
		return true;
	}
#endif

	void Invoke(const FString& Operation, const TSharedRef<FJsonObject>& Args, FResultHandler Handler)
	{
		EnsureConfigured();
#if PLATFORM_ANDROID
		int64 RequestId;
		{
			FScopeLock Lock(&PendingLock);
			RequestId = NextRequestId++;
			Pending.Add(RequestId, MoveTemp(Handler));
		}
		if (!CallInvoke(Operation, ToString(Args), RequestId))
		{
			FResultHandler Failed;
			{
				FScopeLock Lock(&PendingLock);
				Pending.RemoveAndCopyValue(RequestId, Failed);
			}
			if (Failed)
			{
				CompleteLocally(Operation, TEXT("MODULE_NOT_INSTALLED"), TEXT("OneSdkBridge Java class not found — check the plugin's UPL"), MoveTemp(Failed));
			}
		}
#elif PLATFORM_IOS
		OneSdkBridgeIOS::Invoke(Operation, Args, [Handler = MoveTemp(Handler)](const TSharedRef<FJsonObject>& Result)
		{
			// ONEsdk iOS calls back on the main thread, which is not the game thread
			AsyncTask(ENamedThreads::GameThread, [Handler, Result]()
			{
				Handler(Result);
			});
		});
#else
		CompleteLocally(Operation, TEXT("MODULE_NOT_INSTALLED"), TEXT("ONEsdk runs on Android and iOS only"), MoveTemp(Handler));
#endif
	}

	void Post(const FString& Operation, const TSharedRef<FJsonObject>& Args)
	{
#if PLATFORM_ANDROID
		CallInvoke(Operation, ToString(Args), 0);
#elif PLATFORM_IOS
		OneSdkBridgeIOS::Invoke(Operation, Args, nullptr);
#endif
	}

	FString InvokeSync(const FString& Operation, const TSharedRef<FJsonObject>& Args)
	{
#if PLATFORM_ANDROID
		JNIEnv* Env = AndroidJavaEnv::GetJavaEnv();
		jclass Class = BridgeClass();
		if (!Env || !Class)
		{
			return FString();
		}
		static jmethodID Method = Env->GetStaticMethodID(Class, "invokeSync", "(Landroid/app/Activity;Ljava/lang/String;Ljava/lang/String;)Ljava/lang/String;");
		if (!Method)
		{
			return FString();
		}
		auto JOperation = FJavaHelper::ToJavaString(Env, Operation);
		auto JArgs = FJavaHelper::ToJavaString(Env, ToString(Args));
		jstring JResult = static_cast<jstring>(Env->CallStaticObjectMethod(Class, Method, AndroidJavaEnv::GetGameActivityThis(), *JOperation, *JArgs));
		if (Env->ExceptionCheck())
		{
			Env->ExceptionDescribe();
			Env->ExceptionClear();
			return FString();
		}
		return FJavaHelper::FStringFromLocalRef(Env, JResult);
#elif PLATFORM_IOS
		return OneSdkBridgeIOS::InvokeSync(Operation, Args);
#else
		return FString();
#endif
	}

	bool MarkConfigured()
	{
		return !bConfigured.exchange(true);
	}

	void EnsureConfigured()
	{
		if (!bConfigured.load())
		{
			UOneSdkPurchase::Configure(FOneSdkPurchaseConfig());
		}
	}

	static void OnResult(int64 RequestId, const FString& ResultJson)
	{
		FResultHandler Handler;
		{
			FScopeLock Lock(&PendingLock);
			Pending.RemoveAndCopyValue(RequestId, Handler);
		}
		if (!Handler)
		{
			UE_LOG(LogOneSdk, Warning, TEXT("Result for unknown request %lld dropped"), RequestId);
			return;
		}
		AsyncTask(ENamedThreads::GameThread, [Handler = MoveTemp(Handler), ResultJson]()
		{
			Handler(Parse(ResultJson));
		});
	}

	void NotifyPurchasesUpdated(const TSharedRef<FJsonObject>& Result)
	{
		AsyncTask(ENamedThreads::GameThread, [Result]()
		{
			FOneSdkPurchasesUpdated& Updated = UOneSdkPurchase::OnPurchasesUpdated();
			if (!Updated.IsBound())
			{
				UE_LOG(LogOneSdk, Warning, TEXT("[purchase] purchase outside the app dropped — no OnPurchasesUpdated binding (QueryPurchases returns it again)"));
				return;
			}
			Updated.Broadcast(OneSdkPurchaseJson::ParsePurchasesResult(Result));
		});
	}

	static void OnPurchasesUpdated(const FString& ResultJson)
	{
		NotifyPurchasesUpdated(Parse(ResultJson));
	}

	// Set and read on the game thread only
	static FPromotedPurchaseHandler PromotedPurchaseHandler;

	void SetPromotedPurchaseHandler(FPromotedPurchaseHandler Handler)
	{
		PromotedPurchaseHandler = MoveTemp(Handler);
	}

	void NotifyPromotedPurchase(const TSharedRef<FJsonObject>& Product)
	{
		AsyncTask(ENamedThreads::GameThread, [Product]()
		{
			if (PromotedPurchaseHandler)
			{
				PromotedPurchaseHandler(Product);
			}
		});
	}
}

#if PLATFORM_ANDROID

extern "C" JNIEXPORT void JNICALL
Java_com_onestorecorp_sdk_unreal_OneSdkBridge_nativeOnResult(JNIEnv* Env, jclass Clazz, jlong RequestId, jstring ResultJson)
{
	OneSdkBridge::OnResult(static_cast<int64>(RequestId), FJavaHelper::FStringFromParam(Env, ResultJson));
}

extern "C" JNIEXPORT void JNICALL
Java_com_onestorecorp_sdk_unreal_OneSdkBridge_nativeOnPurchasesUpdated(JNIEnv* Env, jclass Clazz, jstring ResultJson)
{
	OneSdkBridge::OnPurchasesUpdated(FJavaHelper::FStringFromParam(Env, ResultJson));
}

#endif

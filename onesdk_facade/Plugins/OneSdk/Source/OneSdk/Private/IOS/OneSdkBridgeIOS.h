// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"

#if PLATFORM_IOS

/**
 * iOS side of OneSdkBridge - calls ONEsdk iOS (OneSdk.purchase on the App Store, StoreKit 2) through its Objective-C API.
 *
 * Same operations and the same result JSON as the Java bridge (OneSdkBridge.java), so the layers above are shared with Android.
 * ONEsdk is always called on the main thread, in the order the calls were made.
 */
namespace OneSdkBridgeIOS
{
	using FDone = TFunction<void(const TSharedRef<FJsonObject>& /*Result*/)>;

	/** Async call from any thread - Done runs exactly once on the main thread. An empty Done means no result is wanted (disconnect) */
	void Invoke(const FString& Operation, const TSharedRef<FJsonObject>& Args, FDone Done);

	/** Sync call from any thread - settings (applied on the main thread, before later calls) and value reads */
	FString InvokeSync(const FString& Operation, const TSharedRef<FJsonObject>& Args);
}

#endif

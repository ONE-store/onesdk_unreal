// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"

DECLARE_LOG_CATEGORY_EXTERN(LogOneSdk, Log, All);

/**
 * Boundary with the native ONEsdk - Java on Android (com.onestorecorp.sdk.unreal.OneSdkBridge), Objective-C on iOS (IOS/OneSdkBridgeIOS).
 *
 * Both sides have the same two entry points: async invoke (result exactly once) and sync invokeSync.
 * Operations, arguments and results are the same JSON on both platforms, so everything above this file is shared.
 * On Android, result callbacks are looked up by request ID, so no C++ object pointer is passed to Java.
 */
namespace OneSdkBridge
{
	using FResultHandler = TFunction<void(const TSharedRef<FJsonObject>& /*Result*/)>;

	/** Async call - Handler runs exactly once on the game thread. ModuleNotInstalled result when not on Android or iOS */
	void Invoke(const FString& Operation, const TSharedRef<FJsonObject>& Args, FResultHandler Handler);

	/** Async call with no result (disconnect) */
	void Post(const FString& Operation, const TSharedRef<FJsonObject>& Args);

	/** Sync call - empty string when not on Android or iOS */
	FString InvokeSync(const FString& Operation, const TSharedRef<FJsonObject>& Args);

	/** Purchases completed outside the app - called by the native side from any thread, broadcast on the game thread */
	void NotifyPurchasesUpdated(const TSharedRef<FJsonObject>& Result);

	/** Receives App Store promoted purchases (the product JSON) on the game thread. One handler - UAppStoreExtensions sets it */
	using FPromotedPurchaseHandler = TFunction<void(const TSharedRef<FJsonObject>& /*Product*/)>;
	void SetPromotedPurchaseHandler(FPromotedPurchaseHandler Handler);

	/** A promoted purchase arrived - called by the native side from any thread */
	void NotifyPromotedPurchase(const TSharedRef<FJsonObject>& Product);

	/** Result made without calling Java (calls not possible on this platform or build configuration). Handler runs on the game thread next tick */
	void CompleteLocally(const FString& Operation, const FString& Status, const FString& Message, FResultHandler Handler);

	/** Configures from Project Settings before the first call (or with the values from Configure if the app called it first) */
	void EnsureConfigured();
	bool MarkConfigured();
}

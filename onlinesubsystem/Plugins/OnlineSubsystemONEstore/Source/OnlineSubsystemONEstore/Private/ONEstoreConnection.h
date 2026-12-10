// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "Templates/Function.h"

class FOnlineSubsystemONEstore;

/**
 * PurchaseClient connection state machine. Every Store/Purchase operation goes through
 * WhenConnected(); the queued work runs (on the game thread) once startConnection() succeeds,
 * or receives the failure code when it does not.
 *
 * NEED_LOGIN(10) / NEED_UPDATE(11) leave the connection Disconnected with a flag set so callers
 * can decide whether to launch the login/update flow and retry.
 */
class FONEstoreConnection
{
public:
	enum class EState : uint8
	{
		Disconnected,
		Connecting,
		Connected
	};

	/** Receives 0 when connected, otherwise the ONE store / plugin response code. */
	using FWaiter = TFunction<void(int32 /*Code*/)>;

	explicit FONEstoreConnection(FOnlineSubsystemONEstore& InOwner);

	EState GetState() const { return State; }
	bool IsConnected() const { return State == EState::Connected; }
	bool IsConnecting() const { return State == EState::Connecting; }
	bool NeedsLogin() const { return bNeedLogin; }
	bool NeedsUpdate() const { return bNeedUpdate; }

	/** Run Fn once connected (next tick if already connected). Starts a connection attempt if needed. */
	void WhenConnected(FWaiter&& Fn);

	/** Begin startConnection() unless one is already in flight. Clears the NEED_* flags for this attempt. */
	void RequestConnect();

	// Called by the subsystem from native callbacks (game thread).
	void OnSetupFinished(int32 Code, const FString& Message);
	void OnServiceDisconnected();

	/** Connect timeout. */
	void Tick(float DeltaSeconds);

	/** Drop all waiters without invoking them (shutdown). */
	void Reset();

	/** Mark disconnected after an explicit endConnection(). */
	void MarkDisconnected();

private:
	void Flush(int32 Code);

	FOnlineSubsystemONEstore& Owner;
	EState State = EState::Disconnected;
	bool bNeedLogin = false;
	bool bNeedUpdate = false;
	TArray<FWaiter> Waiters;
	double ConnectStartTime = 0.0;
};

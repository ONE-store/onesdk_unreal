// Copyright One store Co., Ltd.

#include "ONEstoreConnection.h"
#include "ONEstoreJavaBridge.h"
#include "OnlineSubsystemONEstore.h"
#include "ONEstoreRuntimeSettings.h"
#include "OnlineSubsystem.h"

FONEstoreConnection::FONEstoreConnection(FOnlineSubsystemONEstore& InOwner)
	: Owner(InOwner)
{
}

void FONEstoreConnection::WhenConnected(FWaiter&& Fn)
{
	if (IsConnected())
	{
		Owner.ExecuteNextTick([Fn = MoveTemp(Fn)]()
		{
			Fn(0);
		});
		return;
	}

	Waiters.Add(MoveTemp(Fn));
	RequestConnect();
}

void FONEstoreConnection::RequestConnect()
{
	if (State == EState::Connecting)
	{
		return;
	}

	bNeedLogin = false;
	bNeedUpdate = false;

	if (!FONEstoreJavaBridge::Get().StartConnection())
	{
		UE_LOG_ONLINE(Warning, TEXT("ONEstore: startConnection could not be invoked"));
		State = EState::Disconnected;
		Flush(static_cast<int32>(EONEstoreResponseCode::PluginNotAvailable));
		return;
	}

	State = EState::Connecting;
	ConnectStartTime = FPlatformTime::Seconds();
	UE_LOG_ONLINE(Log, TEXT("ONEstore: connecting to the ONE store service"));
}

void FONEstoreConnection::OnSetupFinished(int32 Code, const FString& Message)
{
	const EState PreviousState = State;

	switch (static_cast<EONEstoreResponseCode>(Code))
	{
	case EONEstoreResponseCode::Ok:
		State = EState::Connected;
		bNeedLogin = false;
		bNeedUpdate = false;
		break;
	case EONEstoreResponseCode::NeedLogin:
		State = EState::Disconnected;
		bNeedLogin = true;
		break;
	case EONEstoreResponseCode::NeedUpdate:
		State = EState::Disconnected;
		bNeedUpdate = true;
		break;
	default:
		State = EState::Disconnected;
		break;
	}

	UE_LOG_ONLINE(Log, TEXT("ONEstore: setup finished %s (%s) -> %s"), *ONEstore::DescribeResponseCode(Code), *Message,
		State == EState::Connected ? TEXT("Connected") : TEXT("Disconnected"));

	Flush(Code);
	Owner.OnConnectionStateChanged();
	if (State == EState::Connected && PreviousState != EState::Connected)
	{
		Owner.OnConnected();
	}
}

void FONEstoreConnection::OnServiceDisconnected()
{
	if (State == EState::Disconnected)
	{
		return;
	}
	UE_LOG_ONLINE(Log, TEXT("ONEstore: service disconnected"));
	State = EState::Disconnected;
	Flush(static_cast<int32>(EONEstoreResponseCode::ServiceDisconnected));
	Owner.OnConnectionStateChanged();
}

void FONEstoreConnection::Tick(float /*DeltaSeconds*/)
{
	if (State != EState::Connecting)
	{
		return;
	}
	const double Timeout = Owner.GetSettings().ConnectTimeoutSeconds;
	if (FPlatformTime::Seconds() - ConnectStartTime > Timeout)
	{
		UE_LOG_ONLINE(Warning, TEXT("ONEstore: startConnection timed out after %.0f seconds"), Timeout);
		State = EState::Disconnected;
		Flush(static_cast<int32>(EONEstoreResponseCode::PluginConnectTimeout));
		Owner.OnConnectionStateChanged();
	}
}

void FONEstoreConnection::Reset()
{
	Waiters.Empty();
	State = EState::Disconnected;
}

void FONEstoreConnection::MarkDisconnected()
{
	State = EState::Disconnected;
	Flush(static_cast<int32>(EONEstoreResponseCode::PluginNotConnected));
}

void FONEstoreConnection::Flush(int32 Code)
{
	// Waiters may enqueue new waiters (retry paths); iterate over a snapshot.
	TArray<FWaiter> Snapshot = MoveTemp(Waiters);
	Waiters.Empty();
	for (FWaiter& Waiter : Snapshot)
	{
		if (Waiter)
		{
			Waiter(Code);
		}
	}
}

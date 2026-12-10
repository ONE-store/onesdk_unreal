// Copyright One store Co., Ltd.

#include "ONEstoreAsyncActions.h"
#include "IONEstoreCommerceExtensions.h"

namespace
{
	const TCHAR* const NotAvailableMessage = TEXT("ONE store online subsystem is not available on this platform");
}

// ---------------------------------------------------------------- QueryStoreInfo

UONEstoreAsyncAction_QueryStoreInfo* UONEstoreAsyncAction_QueryStoreInfo::QueryStoreInfo(UObject* WorldContextObject)
{
	UONEstoreAsyncAction_QueryStoreInfo* Action = NewObject<UONEstoreAsyncAction_QueryStoreInfo>();
	Action->RegisterWithGameInstance(WorldContextObject);
	return Action;
}

void UONEstoreAsyncAction_QueryStoreInfo::Activate()
{
	IONEstoreCommerceExtensions* Ext = IONEstoreCommerceExtensions::Get();
	if (!Ext)
	{
		OnFailure.Broadcast(static_cast<int32>(EONEstoreResponseCode::PluginNotAvailable), NotAvailableMessage);
		SetReadyToDestroy();
		return;
	}
	Ext->QueryStoreInfo(FOnONEstoreStoreInfoComplete::CreateUObject(this, &UONEstoreAsyncAction_QueryStoreInfo::HandleComplete));
}

void UONEstoreAsyncAction_QueryStoreInfo::HandleComplete(int32 Code, const FString& Message, const FString& StoreCode)
{
	if (ONEstore::IsSuccess(Code))
	{
		OnSuccess.Broadcast(StoreCode);
	}
	else
	{
		OnFailure.Broadcast(Code, Message);
	}
	SetReadyToDestroy();
}

// ---------------------------------------------------------------- LaunchUpdateOrInstall

UONEstoreAsyncAction_LaunchUpdateOrInstall* UONEstoreAsyncAction_LaunchUpdateOrInstall::LaunchUpdateOrInstall(UObject* WorldContextObject)
{
	UONEstoreAsyncAction_LaunchUpdateOrInstall* Action = NewObject<UONEstoreAsyncAction_LaunchUpdateOrInstall>();
	Action->RegisterWithGameInstance(WorldContextObject);
	return Action;
}

void UONEstoreAsyncAction_LaunchUpdateOrInstall::Activate()
{
	IONEstoreCommerceExtensions* Ext = IONEstoreCommerceExtensions::Get();
	if (!Ext)
	{
		OnFailure.Broadcast(static_cast<int32>(EONEstoreResponseCode::PluginNotAvailable), NotAvailableMessage);
		SetReadyToDestroy();
		return;
	}
	Ext->LaunchUpdateOrInstall(FOnONEstoreFlowComplete::CreateUObject(this, &UONEstoreAsyncAction_LaunchUpdateOrInstall::HandleComplete));
}

void UONEstoreAsyncAction_LaunchUpdateOrInstall::HandleComplete(int32 Code, const FString& Message)
{
	if (ONEstore::IsSuccess(Code))
	{
		OnSuccess.Broadcast();
	}
	else
	{
		OnFailure.Broadcast(Code, Message);
	}
	SetReadyToDestroy();
}

// ---------------------------------------------------------------- CheckAppLicense

UONEstoreAsyncAction_CheckAppLicense* UONEstoreAsyncAction_CheckAppLicense::CheckAppLicense(UObject* WorldContextObject, bool bStrict, bool bForceRefresh)
{
	UONEstoreAsyncAction_CheckAppLicense* Action = NewObject<UONEstoreAsyncAction_CheckAppLicense>();
	Action->bStrictRequested = bStrict;
	Action->bForceRefreshRequested = bForceRefresh;
	Action->RegisterWithGameInstance(WorldContextObject);
	return Action;
}

void UONEstoreAsyncAction_CheckAppLicense::Activate()
{
	IONEstoreCommerceExtensions* Ext = IONEstoreCommerceExtensions::Get();
	if (!Ext)
	{
		OnFailure.Broadcast(static_cast<int32>(EONEstoreResponseCode::PluginNotAvailable), NotAvailableMessage);
		SetReadyToDestroy();
		return;
	}
	if (!Ext->IsAppLicenseCheckEnabled())
	{
		OnFailure.Broadcast(static_cast<int32>(EONEstoreResponseCode::PluginLicenseDisabled),
			TEXT("App license check is off (UONEstoreRuntimeSettings::bEnableAppLicenseCheck) or was not packaged"));
		SetReadyToDestroy();
		return;
	}
	Ext->QueryAppLicense(bStrictRequested, bForceRefreshRequested,
		FOnONEstoreAppLicenseComplete::CreateUObject(this, &UONEstoreAsyncAction_CheckAppLicense::HandleComplete));
}

void UONEstoreAsyncAction_CheckAppLicense::HandleComplete(const FONEstoreAppLicense& License)
{
	switch (License.Status)
	{
	case EONEstoreLicenseStatus::Granted: OnGranted.Broadcast(License); break;
	case EONEstoreLicenseStatus::Denied:  OnDenied.Broadcast(License); break;
	default:                              OnFailure.Broadcast(License.ErrorCode, License.ErrorMessage); break;
	}
	SetReadyToDestroy();
}

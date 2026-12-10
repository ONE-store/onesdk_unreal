// Copyright One store Co., Ltd.

#include "ONEstoreOnlineFunctionLibrary.h"
#include "IONEstoreCommerceExtensions.h"

bool UONEstoreOnlineFunctionLibrary::IsONEstoreAvailable()
{
	return IONEstoreCommerceExtensions::Get() != nullptr;
}

bool UONEstoreOnlineFunctionLibrary::IsONEstoreReady()
{
	const IONEstoreCommerceExtensions* Ext = IONEstoreCommerceExtensions::Get();
	return Ext && Ext->IsReady();
}

EONEstoreStoreType UONEstoreOnlineFunctionLibrary::GetONEstoreStoreType()
{
	const IONEstoreCommerceExtensions* Ext = IONEstoreCommerceExtensions::Get();
	return Ext ? Ext->GetStoreType() : EONEstoreStoreType::Unknown;
}

FString UONEstoreOnlineFunctionLibrary::GetONEstoreCachedStoreCode()
{
	const IONEstoreCommerceExtensions* Ext = IONEstoreCommerceExtensions::Get();
	return Ext ? Ext->GetCachedStoreCode() : FString();
}

bool UONEstoreOnlineFunctionLibrary::LaunchONEstoreManageSubscription(const FString& PurchaseToken)
{
	IONEstoreCommerceExtensions* Ext = IONEstoreCommerceExtensions::Get();
	return Ext && Ext->LaunchManageSubscription(PurchaseToken);
}

bool UONEstoreOnlineFunctionLibrary::SetONEstoreLogLevel(EONEstoreLogLevel Level)
{
	IONEstoreCommerceExtensions* Ext = IONEstoreCommerceExtensions::Get();
	if (!Ext)
	{
		return false;
	}
	Ext->SetLogLevel(Level);
	return true;
}

FString UONEstoreOnlineFunctionLibrary::DescribeONEstoreResponseCode(int32 ResponseCode)
{
	return ONEstore::DescribeResponseCode(ResponseCode);
}

bool UONEstoreOnlineFunctionLibrary::ParseONEstoreErrorRaw(const FString& ErrorRaw, int32& OutResponseCode)
{
	OutResponseCode = 0;
	static const FString Prefix(TEXT("onestore."));
	if (!ErrorRaw.StartsWith(Prefix))
	{
		return false;
	}
	FString Number = ErrorRaw.Mid(Prefix.Len());
	const bool bNegative = Number.StartsWith(TEXT("-"));
	if (bNegative)
	{
		Number.RightChopInline(1);
	}
	if (Number.IsEmpty() || !Number.IsNumeric())
	{
		return false;
	}
	OutResponseCode = FCString::Atoi(*Number) * (bNegative ? -1 : 1);
	return true;
}

bool UONEstoreOnlineFunctionLibrary::IsONEstoreAppLicenseCheckEnabled()
{
	const IONEstoreCommerceExtensions* Ext = IONEstoreCommerceExtensions::Get();
	return Ext && Ext->IsAppLicenseCheckEnabled();
}

FONEstoreAppLicense UONEstoreOnlineFunctionLibrary::GetONEstoreCachedAppLicense()
{
	const IONEstoreCommerceExtensions* Ext = IONEstoreCommerceExtensions::Get();
	return Ext ? Ext->GetCachedAppLicense() : FONEstoreAppLicense();
}

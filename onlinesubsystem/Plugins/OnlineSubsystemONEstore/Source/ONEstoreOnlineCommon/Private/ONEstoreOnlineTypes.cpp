// Copyright One store Co., Ltd.

#include "ONEstoreOnlineTypes.h"

const TCHAR* LexToString(EONEstoreResponseCode Code)
{
	switch (Code)
	{
	case EONEstoreResponseCode::Ok:                    return TEXT("RESULT_OK");
	case EONEstoreResponseCode::UserCanceled:          return TEXT("USER_CANCELED");
	case EONEstoreResponseCode::ServiceUnavailable:    return TEXT("RESULT_SERVICE_UNAVAILABLE");
	case EONEstoreResponseCode::BillingUnavailable:    return TEXT("RESULT_BILLING_UNAVAILABLE");
	case EONEstoreResponseCode::ItemUnavailable:       return TEXT("RESULT_ITEM_UNAVAILABLE");
	case EONEstoreResponseCode::DeveloperError:        return TEXT("RESULT_DEVELOPER_ERROR");
	case EONEstoreResponseCode::Error:                 return TEXT("RESULT_ERROR");
	case EONEstoreResponseCode::ItemAlreadyOwned:      return TEXT("RESULT_ITEM_ALREADY_OWNED");
	case EONEstoreResponseCode::ItemNotOwned:          return TEXT("RESULT_ITEM_NOT_OWNED");
	case EONEstoreResponseCode::Fail:                  return TEXT("RESULT_FAIL");
	case EONEstoreResponseCode::NeedLogin:             return TEXT("RESULT_NEED_LOGIN");
	case EONEstoreResponseCode::NeedUpdate:            return TEXT("RESULT_NEED_UPDATE");
	case EONEstoreResponseCode::SecurityError:         return TEXT("RESULT_SECURITY_ERROR");
	case EONEstoreResponseCode::BlockedApp:            return TEXT("RESULT_BLOCKED_APP");
	case EONEstoreResponseCode::ServiceDisconnected:   return TEXT("ERROR_SERVICE_DISCONNECTED");
	case EONEstoreResponseCode::ServiceTimeout:        return TEXT("ERROR_SERVICE_TIMEOUT");
	case EONEstoreResponseCode::EmergencyError:        return TEXT("RESULT_EMERGENCY_ERROR");
	case EONEstoreResponseCode::PluginNotInitialized:  return TEXT("PLUGIN_NOT_INITIALIZED");
	case EONEstoreResponseCode::PluginNotFound:        return TEXT("PLUGIN_PURCHASE_NOT_FOUND");
	case EONEstoreResponseCode::PluginTypeUnresolved:  return TEXT("PLUGIN_PRODUCT_TYPE_UNRESOLVED");
	case EONEstoreResponseCode::PluginException:       return TEXT("PLUGIN_JAVA_EXCEPTION");
	case EONEstoreResponseCode::PluginNotConnected:    return TEXT("PLUGIN_NOT_CONNECTED");
	case EONEstoreResponseCode::PluginConnectTimeout:  return TEXT("PLUGIN_CONNECT_TIMEOUT");
	case EONEstoreResponseCode::PluginLaunchFailed:    return TEXT("PLUGIN_LAUNCH_FAILED");
	case EONEstoreResponseCode::PluginNotAvailable:    return TEXT("PLUGIN_NOT_AVAILABLE");
	case EONEstoreResponseCode::PluginAlreadyPending:  return TEXT("PLUGIN_ALREADY_PENDING");
	case EONEstoreResponseCode::PluginInvalidParams:   return TEXT("PLUGIN_INVALID_PARAMS");
	case EONEstoreResponseCode::PluginCheckoutTimeout: return TEXT("PLUGIN_CHECKOUT_TIMEOUT");
	case EONEstoreResponseCode::PluginLicenseDisabled:    return TEXT("PLUGIN_LICENSE_DISABLED");
	case EONEstoreResponseCode::PluginLicenseUnavailable: return TEXT("PLUGIN_LICENSE_UNAVAILABLE");
	case EONEstoreResponseCode::PluginLicenseTimeout:     return TEXT("PLUGIN_LICENSE_TIMEOUT");
	default:                                           return TEXT("UNKNOWN");
	}
}

namespace ONEstore
{
	const TCHAR* ProductTypeToString(EONEstoreProductType Type)
	{
		switch (Type)
		{
		case EONEstoreProductType::InApp:        return TEXT("inapp");
		case EONEstoreProductType::Subscription: return TEXT("subscription");
		case EONEstoreProductType::Auto:         return TEXT("auto");
		default:                                 return TEXT("unknown");
		}
	}

	EONEstoreProductType ProductTypeFromString(const FString& Str)
	{
		if (Str.Equals(TEXT("inapp"), ESearchCase::IgnoreCase))        return EONEstoreProductType::InApp;
		if (Str.Equals(TEXT("subscription"), ESearchCase::IgnoreCase)) return EONEstoreProductType::Subscription;
		if (Str.Equals(TEXT("auto"), ESearchCase::IgnoreCase))         return EONEstoreProductType::Auto;
		return EONEstoreProductType::Unknown;
	}

	EONEstoreProductType ProductTypeFromInt(int32 Value)
	{
		switch (Value)
		{
		case 1:  return EONEstoreProductType::InApp;
		case 2:  return EONEstoreProductType::Subscription;
		case 3:  return EONEstoreProductType::Auto;
		default: return EONEstoreProductType::Unknown;
		}
	}

	EONEstoreStoreType StoreTypeFromInt(int32 Value)
	{
		switch (Value)
		{
		case 1:  return EONEstoreStoreType::ONEstore;
		case 2:  return EONEstoreStoreType::Vending;
		case 3:  return EONEstoreStoreType::Etc;
		default: return EONEstoreStoreType::Unknown;
		}
	}

	int32 LogLevelToAndroidPriority(EONEstoreLogLevel Level)
	{
		switch (Level)
		{
		case EONEstoreLogLevel::Verbose: return 2;
		case EONEstoreLogLevel::Debug:   return 3;
		case EONEstoreLogLevel::Info:    return 4;
		case EONEstoreLogLevel::Warn:    return 5;
		case EONEstoreLogLevel::Error:   return 6;
		default:                         return 4;
		}
	}

	FString MakeErrorRaw(int32 Code)
	{
		return FString::Printf(TEXT("onestore.%d"), Code);
	}

	FString DescribeResponseCode(int32 Code)
	{
		return FString::Printf(TEXT("%s(%d)"), LexToString(static_cast<EONEstoreResponseCode>(Code)), Code);
	}
}

FString FONEstoreAppLicense::ToDebugString() const
{
	switch (Status)
	{
	case EONEstoreLicenseStatus::Granted:
		return FString::Printf(TEXT("GRANTED package=%s strict=%d license=%d chars signature=%d chars"), *PackageName, bStrict ? 1 : 0, License.Len(), Signature.Len());
	case EONEstoreLicenseStatus::Denied:
		return FString::Printf(TEXT("DENIED package=%s strict=%d"), *PackageName, bStrict ? 1 : 0);
	case EONEstoreLicenseStatus::Error:
		return FString::Printf(TEXT("ERROR %s %s"), *ONEstore::DescribeResponseCode(ErrorCode), *ErrorMessage);
	default:
		return TEXT("NOT CHECKED");
	}
}

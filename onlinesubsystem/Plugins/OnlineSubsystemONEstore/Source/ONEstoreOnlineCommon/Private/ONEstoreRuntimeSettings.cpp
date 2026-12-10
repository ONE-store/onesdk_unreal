// Copyright One store Co., Ltd.

#include "ONEstoreRuntimeSettings.h"
#include "Misc/ConfigCacheIni.h"

UONEstoreRuntimeSettings::UONEstoreRuntimeSettings()
{
	CategoryName = TEXT("Plugins");
	SectionName = TEXT("ONE store Online Subsystem");
}

namespace
{
	void ReadBool(const TCHAR* Key, bool& Value)
	{
		GConfig->GetBool(FONEstoreSettingsSnapshot::Section(), Key, Value, GEngineIni);
	}

	void ReadString(const TCHAR* Key, FString& Value)
	{
		GConfig->GetString(FONEstoreSettingsSnapshot::Section(), Key, Value, GEngineIni);
	}
}

FONEstoreSettingsSnapshot FONEstoreSettingsSnapshot::Load()
{
	FONEstoreSettingsSnapshot S;
	ReadString(TEXT("LicenseKey"), S.LicenseKey);
	ReadBool(TEXT("bDisableLocalAcknowledgeAndConsume"), S.bDisableLocalAcknowledgeAndConsume);
	ReadBool(TEXT("bEnableAppLicenseCheck"), S.bEnableAppLicenseCheck);

	bool bDebugLog = false;
	ReadBool(TEXT("bDebugLog"), bDebugLog);
	S.LogLevel = bDebugLog ? EONEstoreLogLevel::Debug : EONEstoreLogLevel::Info;

	return S;
}

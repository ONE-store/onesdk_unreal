// Copyright One store Co., Ltd.

#include "OssLicenseTestScreen.h"
#include "Components/Button.h"
#include "Components/UniformGridPanel.h"
#include "Components/VerticalBox.h"

#include "OnlineSubsystem.h"
#include "OnlineSubsystemUtils.h"
#include "Interfaces/OnlineEntitlementsInterface.h"
#include "Interfaces/OnlineIdentityInterface.h"
#if WITH_ONESTORE_ONLINE
#include "IONEstoreCommerceExtensions.h"
#endif

#define LOCTEXT_NAMESPACE "OssLicenseTestScreen"

namespace
{
	const FLinearColor ONEstoreAccent(1.f, 0.25f, 0.33f);
	const FLinearColor CommonAccent(0.55f, 0.62f, 1.f);
	const FLinearColor NoticeColor(1.f, 0.82f, 0.35f);

	/** Namespace the ONE store subsystem serves the app license entitlement under. */
	const TCHAR* const LicenseNamespace = TEXT("onestore");
}

FText UOssLicenseTestScreen::GetScreenTitle() const
{
	return LOCTEXT("Title", "앱 라이선스 (ALC)");
}

void UOssLicenseTestScreen::NativeConstruct()
{
	Super::NativeConstruct();
	UpdateButtonStates();

#if WITH_ONESTORE_ONLINE
	if (IONEstoreCommerceExtensions* CommerceExtensions = IONEstoreCommerceExtensions::Get())
	{
		AddLog(CommerceExtensions->IsAppLicenseCheckEnabled()
			? TEXT("Press a license check button.")
			: TEXT("App license check is off in this package - turn on bEnableAppLicenseCheck and repackage."));
		return;
	}
#endif
	AddLog(TEXT("License check is a ONE store feature - not available in this build or on this subsystem."));
}

void UOssLicenseTestScreen::NativeDestruct()
{
	if (EntitlementsCompleteHandle.IsValid())
	{
		IOnlineSubsystem* Subsystem = Online::GetSubsystem(GetWorld());
		if (IOnlineEntitlementsPtr Entitlements = Subsystem ? Subsystem->GetEntitlementsInterface() : nullptr)
		{
			Entitlements->ClearOnQueryEntitlementsCompleteDelegate_Handle(EntitlementsCompleteHandle);
		}
		EntitlementsCompleteHandle.Reset();
	}
	Super::NativeDestruct();
}

void UOssLicenseTestScreen::BuildContent(UVerticalBox* Content)
{
	UVerticalBox* Extension = AddSection(Content, LOCTEXT("ExtensionSection", "원스토어 라이선스 확인"), FText::GetEmpty(), ONEstoreAccent);
	UUniformGridPanel* Grid = AddButtonGrid(Extension);
	Button_QueryLicense = AddGridButton(Grid, LOCTEXT("QueryLicense", "라이선스 확인"), [this]() { QueryLicense(false); });
	Button_StrictQueryLicense = AddGridButton(Grid, LOCTEXT("StrictQueryLicense", "Strict 라이선스 확인"), [this]() { QueryLicense(true); });

	UVerticalBox* Standard = AddSection(Content, LOCTEXT("StandardSection", "Online Subsystem으로 확인"), FText::GetEmpty(), CommonAccent);
	AddWideButton(Standard, LOCTEXT("QueryEntitlements", "Entitlements · CanPlay 확인"), [this]() { QueryEntitlements(); });
}

void UOssLicenseTestScreen::QueryLicense(bool bStrict)
{
#if WITH_ONESTORE_ONLINE
	if (bIsQuerying)
	{
		AddLog(TEXT("[Warning] License query already in progress."));
		return;
	}
	IONEstoreCommerceExtensions* CommerceExtensions = IONEstoreCommerceExtensions::Get();
	if (!CommerceExtensions)
	{
		AddLog(TEXT("[License] ONE store extensions are not available."));
		return;
	}

	bIsQuerying = true;
	UpdateButtonStates();
	AddLog(bStrict
		? TEXT("[StrictQueryLicense] Requesting strict license check (server validation)...")
		: TEXT("[QueryLicense] Requesting license check..."));

	// bForceRefresh: ask the SDK every time instead of reusing a recent grant
	CommerceExtensions->QueryAppLicense(bStrict, /*bForceRefresh*/ true, FOnONEstoreAppLicenseComplete::CreateWeakLambda(this, [this](const FONEstoreAppLicense& License)
	{
		bIsQuerying = false;
		UpdateButtonStates();
		switch (License.Status)
		{
		case EONEstoreLicenseStatus::Granted:
			AddLog(FString::Printf(TEXT("[Callback] License GRANTED (%s)\n  License: %s\n  Signature: %s"), *License.PackageName, *License.License, *License.Signature));
			break;
		case EONEstoreLicenseStatus::Denied:
			AddLog(TEXT("[Callback] License DENIED - App is not licensed (register the account under ALC test management)."));
			break;
		default:
			AddLog(FString::Printf(TEXT("[Callback] License ERROR - code %d %s"), License.ErrorCode, *License.ErrorMessage));
			break;
		}
	}));
#else
	AddLog(TEXT("[License] The ONE store plugin is not in this build."));
#endif
}

void UOssLicenseTestScreen::QueryEntitlements()
{
	IOnlineSubsystem* Subsystem = Online::GetSubsystem(GetWorld());
	IOnlineEntitlementsPtr Entitlements = Subsystem ? Subsystem->GetEntitlementsInterface() : nullptr;
	IOnlineIdentityPtr Identity = Online::GetIdentityInterface(GetWorld());
	FUniqueNetIdPtr UserId = Identity.IsValid() ? Identity->GetUniquePlayerId(0) : nullptr;
	if (!Entitlements.IsValid() || !UserId.IsValid())
	{
		AddLog(TEXT("[Entitlements] Entitlements interface unavailable (enable bEnableAppLicenseCheck and repackage)."));
		return;
	}
	if (!EntitlementsCompleteHandle.IsValid())
	{
		EntitlementsCompleteHandle = Entitlements->AddOnQueryEntitlementsCompleteDelegate_Handle(
			FOnQueryEntitlementsCompleteDelegate::CreateUObject(this, &UOssLicenseTestScreen::OnQueryEntitlementsComplete));
	}
	AddLog(TEXT("[Entitlements] QueryEntitlements (app license)..."));
	Entitlements->QueryEntitlements(*UserId, LicenseNamespace);

	// The engine-standard gate: may this user play at all? Console subsystems answer it from the title license.
	Identity->GetUserPrivilege(*UserId, EUserPrivileges::CanPlay,
		IOnlineIdentity::FOnGetUserPrivilegeCompleteDelegate::CreateWeakLambda(this, [this](const FUniqueNetId&, EUserPrivileges::Type, uint32 Results)
		{
			AddLog(FString::Printf(TEXT("[Entitlements] GetUserPrivilege(CanPlay) -> %s (0x%X)"), Results == 0 ? TEXT("allowed") : TEXT("blocked"), Results));
		}));
}

void UOssLicenseTestScreen::OnQueryEntitlementsComplete(bool bWasSuccessful, const FUniqueNetId& UserId, const FString& Namespace, const FString& Error)
{
	if (!bWasSuccessful)
	{
		AddLog(FString::Printf(TEXT("[Entitlements] QueryEntitlements -> failed %s"), *Error));
		return;
	}
	IOnlineSubsystem* Subsystem = Online::GetSubsystem(GetWorld());
	IOnlineEntitlementsPtr Entitlements = Subsystem ? Subsystem->GetEntitlementsInterface() : nullptr;
	TArray<TSharedRef<FOnlineEntitlement>> All;
	if (Entitlements.IsValid())
	{
		Entitlements->GetAllEntitlements(UserId, Namespace, All);
	}
	if (All.IsEmpty())
	{
		AddLog(TEXT("[Entitlements] QueryEntitlements -> OK, app license DENIED (no entitlement)"));
		return;
	}
	for (const TSharedRef<FOnlineEntitlement>& Entitlement : All)
	{
		FString Strict;
		Entitlement->GetAttribute(TEXT("strict"), Strict);
		AddLog(FString::Printf(TEXT("[Entitlements] QueryEntitlements -> OK, %s GRANTED (item %s, status %s, strict %s)"),
			*Entitlement->Id, *Entitlement->ItemId, *Entitlement->Status, *Strict));
	}
}

void UOssLicenseTestScreen::UpdateButtonStates()
{
	for (UButton* Button : { Button_QueryLicense.Get(), Button_StrictQueryLicense.Get() })
	{
		if (Button)
		{
			Button->SetIsEnabled(!bIsQuerying);
		}
	}
}

#undef LOCTEXT_NAMESPACE

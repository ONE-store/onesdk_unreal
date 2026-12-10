// Copyright One store Co., Ltd.

#include "LicenseTestScreen.h"
#include "Components/Button.h"
#include "Components/UniformGridPanel.h"
#include "Components/VerticalBox.h"

namespace
{
	const FLinearColor LicenseAccent(1.f, 0.25f, 0.33f); // ONE store red
}

void ULicenseTestScreen::NativeConstruct()
{
	Super::NativeConstruct();

	UpdateButtonStates();
	if (!UOneStoreExtensions::IsAvailable())
	{
		AddLog(TEXT("[License] License check is a ONE store feature - not available in this build or on this store."));
	}
}

void ULicenseTestScreen::BuildContent(UVerticalBox* Content)
{
	UVerticalBox* Section = AddSection(Content, TEXT("라이선스 확인 · UOneStoreExtensions"),
		TEXT("QueryLicense 는 유효한 캐시를 허용하고(오프라인 사용자), StrictQueryLicense 는 매번 서버에 묻는다. ")
		TEXT("결과의 License · Signature 는 서버에서 다시 검증할 수 있다."), LicenseAccent);

	UUniformGridPanel* Grid = AddButtonGrid(Section);
	Button_Query = AddGridButton(Grid, TEXT("QueryLicense"), [this]() { QueryLicense(false); });
	Button_StrictQuery = AddGridButton(Grid, TEXT("StrictQueryLicense"), [this]() { QueryLicense(true); });
}

void ULicenseTestScreen::QueryLicense(bool bStrict)
{
	if (bIsQuerying)
	{
		return;
	}
	bIsQuerying = true;
	UpdateButtonStates();
	AddLog(bStrict
		? TEXT("[License] strictQueryLicense - asking the server...")
		: TEXT("[License] queryLicense - a valid cache is accepted..."));

	// An empty key means the ONE store license key in the project settings
	const FOneStoreLicenseCallback Done = FOneStoreLicenseCallback::CreateUObject(this, &ULicenseTestScreen::OnLicenseResult, bStrict);
	if (bStrict)
	{
		UOneStoreExtensions::StrictQueryLicense(FString(), Done);
	}
	else
	{
		UOneStoreExtensions::QueryLicense(FString(), Done);
	}
}

void ULicenseTestScreen::OnLicenseResult(const FOneStoreLicenseResult& Result, bool bStrict)
{
	bIsQuerying = false;
	UpdateButtonStates();

	switch (Result.Status)
	{
	case EOneStoreLicenseStatus::Licensed:
		AddLog(FString::Printf(TEXT("[License] GRANTED - license %d chars, signature %d chars (verify them on your server if needed)."),
			Result.License.Len(), Result.Signature.Len()));
		break;

	case EOneStoreLicenseStatus::NotLicensed:
		AddLog(FString::Printf(TEXT("[License] DENIED - the app is not licensed. %s"), *Result.ErrorCode));
		ShowNotice(TEXT("라이선스 안내"), TEXT("이 앱을 구매한 계정이 아닙니다. 원스토어에서 앱을 구매한 뒤 다시 실행해 주세요."), Result.ErrorCode);
		break;

	case EOneStoreLicenseStatus::UserCanceled:
		AddLog(TEXT("[License] Canceled by the user."));
		break;

	case EOneStoreLicenseStatus::StoreActionRequired:
		AddLog(FString::Printf(TEXT("[License] Store action required (%s, code %d) %s"), *Result.ErrorCode, Result.StoreCode, *Result.Message));
		if (UOneStoreExtensions::CanResolveStoreAction(Result.StoreCode))
		{
			// Same as purchases - resolve sign-in (10), update (11) and service off (1010) with the extension, then check again
			UOneStoreExtensions::ResolveStoreAction(Result.StoreCode, FOneStoreCallback::CreateWeakLambda(this,
				[this, bStrict](const FOneStoreResult& Flow)
			{
				AddLog(FString::Printf(TEXT("[License] %s: %s"), *Flow.Operation, *UEnum::GetValueAsString(Flow.Status)));
				if (Flow.IsOk())
				{
					QueryLicense(bStrict);
				}
			}));
		}
		else
		{
			ShowNotice(TEXT("라이선스 안내"), TEXT("원스토어 앱에서 조치가 필요합니다. 원스토어 앱을 확인한 뒤 다시 시도해 주세요."), Result.ErrorCode);
		}
		break;

	default:
		AddLog(FString::Printf(TEXT("[License] ERROR - %s (%s, code %d %s) %s"),
			*UEnum::GetValueAsString(Result.Status), *Result.ErrorCode, Result.StoreCode, *Result.StoreCodeName, *Result.Message));
		ShowNotice(TEXT("라이선스 안내"), TEXT("라이선스를 확인하지 못했습니다. 잠시 후 다시 시도해 주세요."), Result.ErrorCode);
		break;
	}
}

void ULicenseTestScreen::UpdateButtonStates()
{
	const bool bEnabled = !bIsQuerying && UOneStoreExtensions::IsAvailable();
	if (Button_Query)
	{
		Button_Query->SetIsEnabled(bEnabled);
	}
	if (Button_StrictQuery)
	{
		Button_StrictQuery->SetIsEnabled(bEnabled);
	}
}

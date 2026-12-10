// Copyright One store Co., Ltd.

#include "HomeScreenWidget.h"
#include "AppStoreTestScreen.h"
#include "BlueprintDemoScreen.h"
#include "GooglePlayTestScreen.h"
#include "LicenseTestScreen.h"
#include "OneSdkPurchase.h"
#include "OneStoreTestScreen.h"
#include "SamplePurchaseSubsystem.h"
#include "Components/VerticalBox.h"

namespace
{
	const FLinearColor OneSdkAccent(0.62f, 0.50f, 1.f);
	const FLinearColor TestAccent(0.55f, 0.62f, 1.f);
	const FLinearColor BlueprintAccent(0.35f, 0.72f, 1.f);
	const FLinearColor InfoColor(0.86f, 0.88f, 1.f);

	FString StoreLabel(EOneSdkStore Store)
	{
		switch (Store)
		{
		case EOneSdkStore::OneStore:   return TEXT("원스토어");
		case EOneSdkStore::GooglePlay: return TEXT("구글플레이");
		case EOneSdkStore::AppStore:   return TEXT("애플 App Store");
		default:                       return TEXT("없음");
		}
	}
}

void UHomeScreenWidget::BuildContent(UVerticalBox* Content)
{
	const USamplePurchaseSubsystem* Purchases = USamplePurchaseSubsystem::Get(this);

	FString Stores;
	if (UOneSdkPurchase::IsOneStoreIncluded()) Stores += TEXT("원스토어 ");
	if (UOneSdkPurchase::IsGooglePlayIncluded()) Stores += TEXT("구글플레이 ");
	if (UOneSdkPurchase::IsAppStoreIncluded()) Stores += TEXT("애플 App Store ");

	// ── ONEsdk ──
	UVerticalBox* OneSdk = AddSection(Content, TEXT("ONEsdk"),
		TEXT("앱 시작 때 OneSdk.initialize · purchase.configure · connect 를 한다(USamplePurchaseSubsystem)."), OneSdkAccent);
	// Android: the BOM version in the project settings. iOS: the version of the ONEsdk iOS frameworks bundled with the plugin
	AddText(OneSdk, FString::Printf(TEXT("%s %s"), UOneSdkPurchase::IsAppStoreIncluded() ? TEXT("ONEsdk iOS") : TEXT("BOM"),
		*UOneSdkPurchase::GetSdkVersion()), 20, InfoColor);
	AddText(OneSdk, FString::Printf(TEXT("빌드에 든 스토어: %s"), Stores.IsEmpty() ? TEXT("없음") : *Stores), 20, InfoColor);
	AddText(OneSdk, FString::Printf(TEXT("지금 쓰는 스토어: %s"), *StoreLabel(Purchases ? Purchases->GetStore() : EOneSdkStore::None)), 20, InfoColor);

	// ── Purchase test ──
	// Show only the button of the store ONEsdk uses in this run - the store is decided by the build (Flavor, platform) and only one is used at a time.
	// A store that is in the build but not picked by ONEsdk (Google Play in Flavor All) cannot be tested, so it gets no button
	UVerticalBox* Tests = AddSection(Content, TEXT("결제 테스트"),
		TEXT("공통 결제(OneSdk.purchase)와 이 빌드가 쓰는 스토어의 익스텐션을 테스트한다."), TestAccent);

	switch (Purchases ? Purchases->GetStore() : EOneSdkStore::None)
	{
	case EOneSdkStore::OneStore:
		AddWideButton(Tests, TEXT("원스토어 결제 테스트"), [this]() { OpenScreen(UOneStoreTestScreen::StaticClass()); });
		break;
	case EOneSdkStore::GooglePlay:
		AddWideButton(Tests, TEXT("구글 결제 테스트"), [this]() { OpenScreen(UGooglePlayTestScreen::StaticClass()); });
		break;
	case EOneSdkStore::AppStore:
		AddWideButton(Tests, TEXT("애플 결제 테스트"), [this]() { OpenScreen(UAppStoreTestScreen::StaticClass()); });
		break;
	default:
		AddText(Tests, TEXT("이 실행에는 쓸 수 있는 결제 스토어가 없습니다. Android(PackageAndroid.bat OneStore · GooglePlay)나 iOS 로 빌드하세요."), 20, InfoColor);
		break;
	}

	// ── Blueprint demo ──
	UVerticalBox* Blueprint = AddSection(Content, TEXT("Blueprint 데모"),
		TEXT("같은 결제 흐름을 ONEsdk Blueprint 노드로 짠 화면. 그래프는 Content/Blueprints/BP_PurchaseExample 에 있다."), BlueprintAccent);
	AddWideButton(Blueprint, TEXT("Blueprint 데모 열기"), [this]() { OpenScreen(UBlueprintDemoScreen::StaticClass()); });
}

void UHomeScreenWidget::OpenScreenByName(const FString& Name)
{
	if (Name.Equals(TEXT("OneStore"), ESearchCase::IgnoreCase))
	{
		OpenScreen(UOneStoreTestScreen::StaticClass());
	}
	else if (Name.Equals(TEXT("GooglePlay"), ESearchCase::IgnoreCase))
	{
		OpenScreen(UGooglePlayTestScreen::StaticClass());
	}
	else if (Name.Equals(TEXT("AppStore"), ESearchCase::IgnoreCase))
	{
		OpenScreen(UAppStoreTestScreen::StaticClass());
	}
	else if (Name.Equals(TEXT("Blueprint"), ESearchCase::IgnoreCase))
	{
		OpenScreen(UBlueprintDemoScreen::StaticClass());
	}
	else if (Name.Equals(TEXT("License"), ESearchCase::IgnoreCase))
	{
		if (USampleScreenBase* Store = OpenScreen(UOneStoreTestScreen::StaticClass()))
		{
			Store->OpenScreen(ULicenseTestScreen::StaticClass());
		}
	}
	else if (Name.Equals(TEXT("Notice"), ESearchCase::IgnoreCase))
	{
		ShowNotice(TEXT("결제 안내"), TEXT("이 앱에서는 결제할 수 없습니다. 고객센터에 아래 오류 코드를 알려 주세요."), TEXT("ONESTORE-12"));
	}
}

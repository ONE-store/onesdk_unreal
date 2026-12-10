# OnlineSubsystemONEstore

[English](README.md) | 한국어

ONE store 인앱결제(IAP SDK v21)와 앱 라이선스 체크(ALC, 선택)를 Unreal Engine **Online Subsystem v1** 표준 인터페이스로 제공하는 플러그인입니다. 게임 코드는 엔진 기본 In-App Purchase 블루프린트 노드와 `IOnlinePurchase` / `IOnlineStoreV2` / `IOnlineIdentity` / `IOnlineEntitlements`만 사용하며, ONE store 전용 코드를 쓰지 않습니다.

| 표준 인터페이스 | ONE store 동작 |
|---|---|
| `IOnlineStoreV2::QueryOffersById` (BP *Read In App Purchase Information2*) | 상품 상세 조회 → `FOnlineStoreOffer` (`DynamicFields["ProductType"]` = `inapp` / `subscription`) |
| `IOnlinePurchase::Checkout` (*Start an In-App Purchase*) | 결제 UI 실행, 결과를 `FPurchaseReceipt`로 변환 |
| `IOnlinePurchase::FinalizePurchase(User, TransactionId, ValidationInfo)` (*Finalize In-App Purchase Transaction*) | 관리형 → consume, 구독 → acknowledge (영수증의 `productType`으로 판단). 결과는 `IONEstoreCommerceExtensions::OnFinalizeComplete`(C++)로 알립니다 |
| `IOnlinePurchase::QueryReceipts` / `GetReceipts` (*Query for Owned In-App Products*) | 미소비 관리형 + 활성 구독 집계. 앱 복귀 시 자동 재조회, 새 완료 건은 `OnUnexpectedPurchaseReceipt` |
| `IOnlineIdentity::Login` / `IOnlineExternalUI::ShowLoginUI` | ONE store 로그인 플로우 |
| `IOnlineExternalUI::ShowStoreUI` | 구독 관리 화면 (`FShowStoreParams::ProductId`로 특정 구독) |
| `IOnlineEntitlements` / `IOnlineIdentity::GetUserPrivilege(CanPlay)` | 앱 라이선스(ALC) — 가이드의 [라이선스 확인](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem/onestore/license-check) |

OSS v2(`UE::Online::ICommerce`)는 엔진의 `OnlineServicesOSSAdapter`가 자동으로 감쌉니다. 대상 엔진은 **Unreal Engine 5.8**입니다.

> 탑재 절차와 API 설명은 [OnlineSubsystemONEstore 가이드](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem)([English](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem))에 있습니다. 이 README는 이 폴더에 들어 있는 것(모듈, 의존 SDK)과 꼭 알아야 할 주의만 적습니다.

> 이 플러그인과 ONEsdk 플러그인(OneSdk)은 한 프로젝트에서 함께 쓰지 않습니다. 둘 다 같은 Android 프로젝트 설정을 기록하고 같은 원스토어 구매를 처리하며, 함께 컴파일되지 않습니다. 함께 켜져 있으면 빌드가 원인을 출력하고 중단됩니다.

## 가이드

| 찾는 내용 | 가이드 |
|---|---|
| 플러그인을 프로젝트에 넣고 처음 실행하기 | [설치](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem/getting-started/installation) · [퀵스타트](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem/getting-started/quickstart) |
| 개발자센터에 앱과 상품 등록 | [스토어 준비](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem/store-setup) |
| 프로젝트 설정(라이선스 키 · 서버 측 consume/acknowledge · ALC · Test Store · SDK 버전)과 설정이 아닌 고정 동작 | [플러그인 설정](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem/editor/settings) |
| 스토어별 프로필, Apply Store, Release Check, Build 버튼 | [Store Profiles 와 스토어 적용](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem/editor/store-profiles) · [빌드 점검과 패키징](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem/editor/build) |
| 명령줄 · CI(`PackageForStore` 스크립트의 매개변수와 동작, `ONEstoreApplyStore` 커맨드릿) | [명령줄 · CI 빌드](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem/editor/command-line) |
| 상품 조회 · 구매 · 확정 · 구독 | [Blueprint 결제 흐름](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem/purchase/blueprint) · [상품 조회](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem/purchase/query-products) · [구매 요청과 처리](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem/purchase/buy-and-confirm) · [미확인 구매 정리와 구매 복원](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem/purchase/pending-purchases) · [구독 판매 및 변경](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem/purchase/subscriptions) |
| 영수증 형식과 서버 검증 | [서버 구매 검증](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem/purchase/server-verification) |
| 앱 라이선스 체크(ALC) | [라이선스 확인](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem/onestore/license-check) |
| ONE store 고유 기능(`IONEstoreCommerceExtensions`)과 운영 중 처리 | [IONEstoreCommerceExtensions](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem/onestore/extensions) · [운영 중 처리할 상황](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem/onestore/operations) |
| Google Play 게임의 전환, 두 스토어 병행 빌드 | [Google Play 에서 전환](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem/migration/migration-google-play) · [두 스토어 병행 빌드](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem/migration/dual-store-build) |
| 테스트와 출시 | [기기 테스트](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem/test-and-release/testing) · [출시 전 체크리스트](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem/test-and-release/release-checklist) |
| 문제 해결 | [자주 겪는 문제](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem/troubleshooting/troubleshooting) · [로그](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem/troubleshooting/logs) |
| 인터페이스 · 노드 · 타입 · 영수증 형식 · 응답 코드 · 설정 항목 · 콘솔 명령 | [C++ · Blueprint API 한눈에](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem/reference) |

가이드에 없는 값 하나: Test Store 드롭다운에는 None(국내 상용)과 Global(`onestore_01`)만 있고, `onestore_02`(미국)는 `DevOption`에 ini로만 지정합니다.

## 구성

| 모듈 | 플랫폼 | 내용 |
|---|---|---|
| `ONEstoreOnlineCommon` | 전 플랫폼 | Project Settings(`UONEstoreRuntimeSettings`), 확장 API(`IONEstoreCommerceExtensions`), BP 함수 라이브러리·async 노드 |
| `OnlineSubsystemONEstore` | Android | 서브시스템·인터페이스 구현·Java 헬퍼·UPL(SDK 의존성, 매니페스트) |
| `ONEstoreOnlineEditor` | 에디터 | Project Settings의 Store Profiles 화면, Apply Store, Release Check, Build 버튼, `ONEstoreApplyStore` 커맨드릿 |

ONE store SDK는 패키징할 때 Gradle이 Maven Central에서 받습니다. 프로젝트 설정 `SdkIapVersion` / `SdkLicensingVersion`의 기본값은 `com.onestorecorp.sdk:sdk-iap` `21.04.00`, `sdk-licensing` `2.2.1`이고, `sdk-licensing`은 ALC를 켠 빌드에만 들어갑니다.

명령줄 빌드 스크립트는 `Scripts/PackageForStore.ps1`(`PackageForStore.bat` 래퍼)이고, 스토어별 `AndroidEngine.ini` 틀은 `Scripts/Templates/`에 있습니다.

## 주의

- 관리형 상품은 consume, 구독은 acknowledge를 **3일 안에** 해야 합니다(미처리 시 자동 환불). 앱 시작 시 `QueryReceipts` → 미지급 건 지급 → Finalize를 반드시 돌리세요. 이후 변화는 앱 복귀 시 자동 재조회와 `OnUnexpectedPurchaseReceipt`가 알려 줍니다.
- GooglePlay IAP와 동시 활성화하지 마십시오: `bEnableGooglePlaySupport=False`, `[OnlineSubsystemGooglePlay.Store] bSupportsInAppPurchasing=false`. *Apply Store*와 `PackageForStore.ps1`이 스토어에 맞게 이 값을 씁니다. 두 스토어를 모두 출시하면 스토어마다 *Apply Store* 뒤 빌드하거나 *Build Test APK* / *Build Release AAB* 또는 스크립트로 빌드합니다.
- 연결 단계에서 `RESULT_SECURITY_ERROR(12) 비정상 앱에서 결제가 요청되었습니다`가 나오면 ONE store 측 검증 실패입니다 — 단말 계정을 인앱결제 테스트 ID(Sandbox)로 등록하거나, 개발자센터 APK와 같은 키로 서명한 빌드를 사용하세요. 조치 후 앱을 재시작하지 않아도 다음 작업에서 자동 재연결합니다.
- 에디터와 Windows에는 ONE store 서브시스템이 없습니다. 프로젝트가 다른 플랫폼 서비스를 지정하지 않았다면 엔진의 NULL 서브시스템이 대신 응답합니다(가짜 상품, 완료되지 않는 구매, ONE store 확장 기능 없음). 화면과 호출 흐름은 여기서 볼 수 있고, 실제 결제 흐름은 Android 단말에서 확인합니다.

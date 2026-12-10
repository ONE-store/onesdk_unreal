# ONEsdk (Unreal)

[English](README.md) | 한국어

ONEsdk 네이티브 바이너리(Android · iOS)를 언리얼에서 쓰는 플러그인입니다. ONEsdk 결제(`OneSdk.purchase`)와 스토어 확장을 기능별 클래스(`UOneSdkPurchase` · `UOneStoreExtensions` · `UPlayStoreExtensions` · `UAppStoreExtensions`)로 엽니다.
엔진 래퍼는 네이티브 ONEsdk 의 결과를 엔진으로 옮기기만 합니다.

> 탑재 절차와 API 설명은 [ONEsdk 언리얼 플러그인 가이드](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/unified)([English](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/unified))에 있습니다. 이 README 는 이 폴더에 들어 있는 것(바이너리 · 구현 · 파일 구조)을 설명합니다.

> 이 플러그인과 OnlineSubsystemONEstore 플러그인은 한 프로젝트에서 함께 쓰지 않습니다. 둘 다 같은 Android 프로젝트 설정을 기록하고 같은 원스토어 구매를 처리하며, 함께 컴파일되지 않습니다. 함께 켜져 있으면 빌드가 원인을 출력하고 중단됩니다.

- 결제는 `UOneSdkPurchase` 하나로 원스토어 · 구글플레이 · App Store 를 같은 API 로 씁니다. 구독 관리 화면(`LaunchManageSubscription`)도 공통 API 입니다. 연결 · 재연결 · 큐 · 콜백 1회 · 구매 중복 방지 · 입력 검증 · 실패 로그는 ONEsdk 가 합니다.
- 원스토어에만 있는 기능(로그인 · 설치/업데이트 · 월정액 · 스토어 코드 · **라이선스**)은 `UOneStoreExtensions` 로 엽니다(Java `storeExtensions(OneStoreExtensions.class)`).
- 구글플레이에만 있는 기능(구매의 계정 ID)은 `UPlayStoreExtensions` 로 엽니다(Java `storeExtensions(GooglePlayExtensions.class)`).
- App Store 에만 있는 기능(구매 복원 · 환불 요청 · 계정 토큰 · 스토어프론트 · 오퍼 코드 · 홍보 구매)은 `UAppStoreExtensions` 로 엽니다(Swift `storeExtensions(AppStoreExtensions.self)`).
- Android 는 어떤 스토어 어댑터가 APK 에 들어가는지를 **Flavor** 설정 하나로 정합니다. iOS 빌드의 스토어는 늘 App Store 입니다. 같은 게임 코드가 모든 Flavor 와 iOS 에서 그대로 컴파일됩니다.

## 가이드

| 찾는 내용 | 가이드 |
|---|---|
| 플러그인을 프로젝트에 넣고 처음 실행하기 | [설치](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/unified/getting-started/installation) · [퀵스타트](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/unified/getting-started/quickstart) |
| 스토어에 앱과 상품 등록 | [스토어 준비](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/unified/store-setup) |
| 프로젝트 설정(Flavor · 라이선스 키 · BOM 버전 · Maven 저장소와 인증) | [ONEsdk 설정](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/unified/editor/settings) |
| 스토어별 프로필, Apply Store, Release Check, Build 버튼 | [Android Store Profiles 와 스토어 적용](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/unified/editor/store-profiles) · [iOS Store Profile](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/unified/editor/ios-store-profile) · [빌드 점검과 패키징](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/unified/editor/build) |
| 명령줄 · CI(`OneSdkApplyStore` 커맨드렛, `ONESDK_FLAVOR`) | [명령줄 · CI 빌드](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/unified/editor/command-line) |
| 상품 조회 · 구매 · 확정 · 구독(C++) | [상품 조회](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/unified/purchase/query-products) · [구매 요청과 처리](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/unified/purchase/buy-and-confirm) · [미확인 구매 정리와 구매 복원](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/unified/purchase/pending-purchases) · [구독 판매 및 변경](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/unified/purchase/subscriptions) |
| Blueprint | [Blueprint 노드](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/unified/purchase/blueprint) |
| 서버에서 구매 검증 | [서버 구매 검증](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/unified/purchase/server-verification) |
| 원스토어 확장(로그인 · 업데이트 화면, 라이선스) | [원스토어 로그인 · 업데이트 화면 처리](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/unified/store-features/store-actions) · [라이선스 확인](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/unified/store-features/license-check) |
| 구글플레이 · App Store | [Google Play 빌드](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/unified/store-features/google-play) · [Apple App Store](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/unified/store-features/app-store) |
| 테스트와 출시 | [기기 테스트](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/unified/test-and-release/testing) · [출시 전 체크리스트](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/unified/test-and-release/release-checklist) |
| 문제 해결 | [자주 겪는 문제](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/unified/troubleshooting/troubleshooting) · [로그](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/unified/troubleshooting/logs) |
| 클래스 · 함수 · 설정 항목, 네이티브 ONEsdk 와의 대응 | [C++ · Blueprint API 한눈에](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/unified/reference) |

## 지원 플랫폼

| 플랫폼 | 스토어 | 네이티브 ONEsdk | 빌드 |
|---|---|---|---|
| Android | 원스토어 · 구글플레이 (Flavor 로 고름) | ONEsdk Android — Maven 저장소에서 받음. 버전은 BOM `OneSdkVersion` (샘플은 `1.0.0`) | Windows 에디터의 Build 버튼 · 샘플의 `PackageAndroid.bat` |
| iOS | App Store | ONEsdk iOS `1.0.1` — 플러그인에 들어 있음. 최소 iOS 15.0 | Mac 에디터의 Build 버튼 · 샘플의 `PackageIOS.sh`. Xcode 27 이상 · UE 5.8.4 이상 |
| 그 밖 (에디터 · PC 실행) | 없음 | 없음 | 컴파일되고, 모든 요청이 `ModuleNotInstalled` 로 끝남 |

Unreal Engine 은 Android 빌드 5.5 이상, iOS 빌드 5.8.4 이상을 지원합니다.

## ONEsdk 바이너리

### Android

Maven 저장소에서 받습니다. `OneSdkMavenUrl` 을 비우면 Maven Central, 적으면 그 저장소에서 받습니다. 버전은 BOM 이 정합니다.

| 모듈 | 언제 |
|---|---|
| `com.onestorecorp.onesdk:onesdk-bom:<OneSdkVersion>` (platform) | 늘 |
| `com.onestorecorp.onesdk:onesdk` | 늘 |
| `com.onestorecorp.onesdk:onesdk-purchase-onestore` | Flavor `OneStore` · `All` |
| `com.onestorecorp.onesdk:onesdk-purchase-googleplay` | Flavor `GooglePlay` · `All` |

원스토어 어댑터가 의존하는 원스토어 SDK(sdk-iap 등)도 Maven Central 에서 받으므로 별도 저장소는 필요 없습니다. 별도 저장소를 쓸 때 주소와 인증 정보를 두는 곳은 가이드의 [ONEsdk 설정](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/unified/editor/settings)에 있습니다.

### iOS

플러그인의 `Source/ThirdParty/OneSdkIOS` 에 들어 있어 따로 받을 것이 없습니다. 지금 버전은 ONEsdk iOS `1.0.1` 입니다(`BUILD_INFO.json` 에 태그 · 커밋 · 체크섬). 같은 폴더의 `LICENSE.txt` · `NOTICE.txt` 는 ONEsdk iOS 의 라이선스 고지문입니다. ONEsdk iOS 는 [원스토어 SDK서비스 이용약관](https://m.onestore.co.kr/common/license/ONESTORE_SDK_TERMS.html)을 따르며, 플러그인 소스의 라이선스가 적용되지 않습니다.

| 프레임워크 | 내용 |
|---|---|
| `OneSDKCore` | 코어 |
| `OneSDKPurchaseAPI` | 결제 API |
| `OneSDK` | 진입점(`OneSdk`) |
| `OneSDKPurchase` | App Store 결제 구현(StoreKit 2) |

- 동적 Swift xcframework 입니다. iOS 빌드에서 `OneSdk.Build.cs` 가 네 개를 실행 파일에 링크하고 앱에 넣습니다. Android 스토어 모듈과 `Flavor` 는 iOS 빌드에 쓰이지 않습니다.
- 새 버전으로 바꿀 때는 `Source/ThirdParty/OneSdkIOS/UpdateFrameworks.sh <ONEsdk iOS 패키지 폴더>` 를 실행합니다. 체크섬을 확인한 뒤 프레임워크, `BUILD_INFO.json`, 고지문(`LICENSE.txt` · `NOTICE.txt`)을 교체합니다.

## 구현

### Flavor 가 빌드에 반영되는 방식

1. `OneSdk.Build.cs` 가 Flavor 를 읽습니다(환경 변수 `ONESDK_FLAVOR` → 프로젝트 설정의 `Flavor`).
2. `OneSdk_UPL.xml`(저장소 · BOM · `onesdk` · Java 다리)은 늘 등록하고, `OneSdk_OneStore_UPL.xml`(`onesdk-purchase-onestore`) · `OneSdk_GooglePlay_UPL.xml`(`onesdk-purchase-googleplay`)은 Flavor 에 든 것만 등록합니다.
3. C++ 에는 `ONESDK_WITH_ONESTORE` · `ONESDK_WITH_GOOGLEPLAY` · `ONESDK_WITH_APPSTORE` (0/1)가 정의됩니다.
4. 원스토어 계약 타입(`purchase.api.onestore`)은 `onesdk` 에 늘 들어 있어 Java 다리는 모든 Flavor 에서 같게 컴파일되고, 원스토어 어댑터가 없는 실행에서는 `storeExtensions` 가 null → `UOneStoreExtensions::IsAvailable()` 가 false 입니다.

iOS 빌드에서는 Flavor 와 무관하게 Android UPL 을 등록하지 않고 ONEsdk iOS 프레임워크를 링크합니다. `ONESDK_WITH_APPSTORE` 만 1 이고, 빌드 로그에 `OneSdk: Flavor=… (ONEstore=False, GooglePlay=False, AppStore=True)` 가 나옵니다.

`All` 빌드에는 두 어댑터가 모두 들어가지만, ONEsdk 코어는 앱이 시작할 때 스토어 어댑터를 하나만 쓰므로 원스토어로 결제됩니다. 플러그인 코드나 `Configure` 로 고르는 것이 아닙니다. 구글플레이 결제는 `GooglePlay` 빌드로 테스트합니다.

### 네이티브 ONEsdk 를 부르는 방식

플러그인의 C++ API 는 네이티브 ONEsdk 와 같은 이름을 씁니다(`connect` · `queryProductDetails` · `purchase` · `consume` · `acknowledge` · `queryPurchases` · `launchManageSubscription`). ONEsdk iOS(Swift)도 메서드 이름 · 인자 순서 · 규칙이 Android Java API 와 같습니다. 이름별 대응은 가이드의 [C++ · Blueprint API 한눈에](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/unified/reference)에 있습니다.

`OneSdk.initialize`(iOS 는 `OneSdk.configure`)와 `OneSdk.purchase.configure` 는 첫 호출 때 플러그인이 프로젝트 설정으로 합니다. 키를 바꾸려면 `UOneSdkPurchase::Configure` 를 부릅니다.

JNI 로 Java 객체를 넘기지 않기 위해 다리가 `ProductDetails`(상품 ID 별) · `PurchaseData`(구매 토큰 별)를 받아 두고, 구매 · 확정 때 다시 넘깁니다. 받아 두지 않은 것은 한 번 조회해서 찾습니다. iOS 다리(`OneSdkBridgeIOS`)도 같은 연산 이름과 결과 JSON 을 쓰고 같은 방식으로 객체를 받아 둡니다. ONEsdk iOS 는 메인 스레드에서 부르고 결과는 게임 스레드로 돌려줍니다.

## 파일 구조

```
Plugins/OneSdk/
├── OneSdk.uplugin
├── README.md · README_ko.md
├── Source/OneSdkEditor/                ← 에디터 전용: Android Store Profiles(상태 · Apply Store · Release Check · Build Test APK / Build Release AAB) · iOS Store Profile(프로필 기록 · iOS Release Check · Build iOS Test App / Build iOS Release Archive) · OneSdkApplyStore 커맨드렛
├── Source/ThirdParty/OneSdkIOS/        ← ONEsdk iOS xcframework(zip) 4개 · BUILD_INFO.json · LICENSE.txt · NOTICE.txt · UpdateFrameworks.sh
└── Source/OneSdk/
    ├── OneSdk.Build.cs                 ← Flavor → UPL 등록 · iOS 프레임워크 링크 · ONESDK_WITH_* 정의
    ├── OneSdk_UPL.xml                  ← Maven 저장소 · BOM · onesdk · Java 다리 (늘)
    ├── OneSdk_OneStore_UPL.xml         ← onesdk-purchase-onestore · dev_option
    ├── OneSdk_GooglePlay_UPL.xml       ← onesdk-purchase-googleplay
    ├── Java/
    │   ├── OneSdkBridge.java           ← JNI 입구 · ONEsdk 호출 · 결과 → JSON
    │   ├── PlayOptions.java            ← PlayStorePurchaseOptions 만들기
    │   └── Json.java
    ├── Public/                         ← UOneSdkPurchase · UOneStoreExtensions · UPlayStoreExtensions · UAppStoreExtensions · 타입 · async 노드 · 설정
    └── Private/                        ← JNI 브리지 · JSON 변환 · 구현
        └── IOS/OneSdkBridgeIOS.*       ← iOS 브리지: ONEsdk iOS(ObjC 인터페이스) 호출 · 결과 → JSON
```

## 알려진 한계

- 원스토어 ALC 는 확인 중 메인 스레드를 최대 10초 막을 수 있습니다 — 라이선스 확인은 첫 화면 진입 전, 로딩 중에 부르세요.
- `AUTO`(원스토어 월정액)는 원스토어에서만 동작합니다.
- App Store 는 구독 변경의 `OldPurchase` · `ReplacementMode` 를 쓰지 않습니다. 변경 방식은 App Store Connect 의 구독 그룹이 정합니다.
- iOS 패키징은 Mac 에서만 됩니다. Windows 에디터에서는 iOS Store Profile 입력과 Release Check 만 할 수 있습니다.
- Android · iOS 가 아닌 플랫폼에서는 모든 요청이 `ModuleNotInstalled` 로 끝납니다.

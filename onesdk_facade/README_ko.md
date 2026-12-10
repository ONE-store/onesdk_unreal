# OneSdkFacadeDemo

[English](README.md) | 한국어

언리얼 플러그인 **ONEsdk**(`Plugins/OneSdk`)로 원스토어 · 구글플레이 · App Store(iOS) 인앱결제와 원스토어 라이선스(ALC)를 연동하는 언리얼 엔진 5 샘플입니다.
플러그인은 네이티브 ONEsdk(`OneSdk.purchase`) 바이너리를 감싸고, 결제 코드는 스토어 중립 모델을 씁니다.

게임 코드(`Source/`)는 스토어를 모릅니다. 빌드 옵션 하나로 APK 구성이 바뀝니다.

| 빌드 옵션 (Flavor) | APK 에 들어가는 결제 기능 |
|---|---|
| `OneStore` | 원스토어 결제 · 라이선스만 |
| `GooglePlay` | 구글플레이 결제만 |
| `All` | 둘 다 — 어느 어댑터를 쓸지는 ONEsdk 코어가 정함 |

iOS 로 빌드하면 Flavor 와 무관하게 App Store 결제가 들어갑니다(플러그인에 든 ONEsdk iOS, StoreKit 2).

## 요구 사항

- **Unreal Engine 5.8** (iOS 빌드는 5.8.4 이상)

**Android 빌드**

- Windows, Visual Studio 2022 (C++ 게임 개발 워크로드)
- UE 5.8 Android 빌드 환경 (Android SDK/NDK · JDK)
- 테스트 기기: 원스토어 빌드는 원스토어 앱 설치, 구글플레이 빌드는 Play 스토어 · Play Console 에 등록된 앱과 상품

**iOS 빌드**

- Mac, Xcode 27 이상 (확인한 버전: macOS 27.2 · Xcode 27.2)
- Apple Developer Program 팀. 팀 ID 를 *iOS Store Profile > Team ID* 에 넣고, 그 팀 계정이 Xcode 에 로그인돼 있어야 합니다(자동 서명, *Xcode > Settings > Accounts*)
- 테스트 기기: iOS 15 이상, 샌드박스 테스터 계정. 상품은 자신의 App Store Connect 앱에 등록합니다

## ONEsdk 바이너리

Android 빌드는 Gradle 이 ONEsdk 바이너리(`com.onestorecorp.onesdk:*`)를 Maven Central 에서 받습니다. `Config/DefaultEngine.ini` 의 `OneSdkMavenUrl=` 이 비어 있으면 Maven Central 이고, 저장소나 계정 설정은 필요 없습니다. 자체 미러 같은 별도 저장소를 쓸 때만 URL 을 적습니다([ONEsdk 설정](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/unified/editor/settings)).

iOS 빌드는 저장소가 필요 없습니다. ONEsdk iOS 프레임워크(`1.0.1`)가 플러그인의 `Source/ThirdParty/OneSdkIOS` 에 들어 있습니다.

## 빌드 옵션 바꾸기 (Android)

**방법 1 — 에디터**: *Project Settings > Plugins > ONEsdk > Android Store Profiles* 에서 **Apply Store**(`ONE store` · `Google Play` · `Both (test)`)로 스토어를 고르고, **Build Test APK**(기기 테스트용 Development APK)나 **Build Release AAB**(스토어 업로드용 Shipping AAB)를 누릅니다. 결과물은 `Build/Packages/<Flavor>-<Development|Shipping>/` 에 생깁니다. 버튼 설명은 가이드의 [Android Store Profiles 와 스토어 적용](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/unified/editor/store-profiles) · [빌드 점검과 패키징](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/unified/editor/build)에 있습니다.

**방법 2 — 패키징 스크립트** (`DefaultEngine.ini` 를 바꾸지 않고 Flavor 별 APK 를 만든다. 에디터를 닫고 실행):

```bat
PackageAndroid.bat OneStore              :: 원스토어 전용
PackageAndroid.bat GooglePlay            :: 구글플레이 전용
PackageAndroid.bat OneStore Shipping     :: 원스토어 업로드용 AAB
PackageAndroid.bat All                   :: 둘 다(테스트 APK 만)
```

같은 일을 하는 Flavor 별 배치도 있습니다 — `PackageAndroid_OneStore.bat` · `PackageAndroid_GooglePlay.bat` · `PackageAndroid_All.bat` (인자는 `Development`(기본, 테스트 APK) 또는 `Shipping`(업로드용 AAB) — `All` 은 Development 만).

결과는 `Build\Packages\<Flavor>-<Config>\` 에 생깁니다. 엔진이 기본 위치가 아니면 `set UE_ROOT=D:\UE_5.8` 후 실행합니다.

빌드 로그에서 `OneSdk: Flavor=OneStore (ONEstore=True, GooglePlay=False, AppStore=False)` 줄로 적용된 구성을 확인할 수 있고, 앱 화면 로그 첫 줄(`[Build] Stores in this build: …`)에도 나옵니다.

## iOS 빌드 (Mac)

**방법 1 — 에디터**: *Project Settings > Plugins > ONEsdk > iOS Store Profile* 에서 프로필을 고치고 **Build iOS Test App**(결과물 `Build/Packages/AppStore-Development/IOS/OneSdkFacadeDemo.app`)이나 **Build iOS Release Archive**(결과물은 Xcode 아카이브 보관함 `~/Library/Developer/Xcode/Archives/<날짜>/`)를 누릅니다. 두 버튼은 Mac 에디터에서만 켜집니다. 설명은 가이드의 [iOS Store Profile](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/unified/editor/ios-store-profile)에 있습니다.

**방법 2 — 패키징 스크립트** (에디터를 닫고 실행):

```bash
./PackageIOS.sh              # 기기 테스트용 앱
./PackageIOS.sh Shipping     # App Store 업로드용 아카이브
```

엔진이 기본 위치(`/Users/Shared/Epic Games/UE_5.8`)가 아니면 `UE_ROOT=<경로> ./PackageIOS.sh` 로 실행합니다.

- 빌드 로그의 `OneSdk: Flavor=… (ONEstore=False, GooglePlay=False, AppStore=True)` 줄로 App Store 빌드인지 확인합니다.
- 빌드 번호는 패키징마다 1씩 올라갑니다(`Build/BatchFiles/Mac/UpdateVersionAfterBuild.sh`). 카운터 파일(`Build/IOS/<프로젝트 폴더 이름>.PackageVersionCounter`)은 PC 마다 따로이고 저장소에 올리지 않습니다.
- 기기 설치: `xcrun devicectl device install app --device <기기 ID> Build/Packages/AppStore-Development/IOS/OneSdkFacadeDemo.app`
- App Store Connect 업로드(TestFlight)는 Xcode 의 Organizer 나 App Store Connect API 키로 합니다 — [명령줄 · CI 빌드](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/unified/editor/command-line)의 「4. App Store Connect 업로드」.
- 빌드 산출물 정리: `./CleanIOSBuildCache.sh`(iOS 빌드 캐시만) · `./CleanProject.sh`(프로젝트 전체).

## 스토어 설정

`Config/DefaultEngine.ini` `[/Script/OneSdk.OneSdkSettings]`

샘플에 든 패키지 이름 · Bundle ID 는 예시 값(`com.mycompany.mygame`)이고, 원스토어 라이선스 키는 비어 있습니다. 결제를 테스트하려면 자신의 앱 값을 넣고, 상품은 같은 상품 ID 로 등록하거나 상품 표(`Content/IAP/DT_Products`)를 고칩니다.

- `OneStorePublicKey` — 원스토어 개발자센터 라이선스 키. 샘플에는 비어 있습니다 — 자신의 앱의 키를 넣습니다(비어 있으면 Release Check 가 오류로 알립니다). 결제 서명 검증과 라이선스 확인에 씁니다.
- `OneSdkMavenUrl` · `OneSdkVersion` — ONEsdk 저장소(비우면 Maven Central) · BOM 버전.
- `OneStoreProfile` · `GooglePlayProfile` — 스토어별 패키지 이름 · 앱 이름 · 아이콘. Apply Store 버튼과 `PackageAndroid.bat` 가 이 값을 씁니다.
- 패키지 이름은 스토어마다 다릅니다. 아래는 예시 값입니다 — 자신의 패키지 이름으로 바꿉니다.
  - 원스토어 배포용(`OneStore` · `All`): `com.mycompany.mygame`
  - 구글플레이 배포용(`GooglePlay`): `com.mycompany.mygame.play`
  - 원스토어 개발자센터 · Play Console 에 각 패키지와 같은 상품 ID 로 앱을 등록해야 결제를 테스트할 수 있습니다.
- 서명 키는 두 빌드 모두 `Build/Android/release.jks`(alias `mygame`)로 설정돼 있습니다. 이 키스토어는 저장소에 없습니다 — 자신의 키스토어를 `Build/Android` 에 두고 프로필의 `Key Store` · `Key Alias` 를 고칩니다. 비밀번호는 같은 키스토어라도 `Config/UserEngine.ini`(git 제외)의 `[OneSdkSigning.OneStore]` · `[OneSdkSigning.GooglePlay]` 에 각각 `KeyStorePassword=` · `KeyPassword=` 로 적습니다. *Android Store Profiles > Signing Passwords* 의 **Open UserEngine.ini** 가 빈 섹션을 만들어 열어 줍니다.
- 앱 이름 · 아이콘도 스토어마다 다릅니다(Android Store Profiles).
  - 원스토어(`OneStore` · `All`): `ONEsdk 원스토어`, 아이콘 `Build/Android/Icons/icon_OneStore_1024.png`(구석에 `O` 표시)
  - 구글플레이: `ONEsdk 구글`, 아이콘 `Build/Android/Icons/icon_GooglePlay_1024.png`(구석에 `G` 표시)
  - 적용할 때 원본에서 해상도별 아이콘을 만들어 `Build/Android/res` 에 덮어씁니다.
- 버전도 스토어별입니다(Android Store Profiles 의 `Version Code` · `Version Name` · `Target Sdk Version`). targetSdk 는 원스토어 34 · 구글플레이 36 입니다. 스토어에 새로 올릴 때 그 스토어 프로필의 `Version Code` 를 올립니다(스토어에 올라간 값보다 커야 합니다).
- 구글플레이 구매 서명을 기기에서도 검증하려면 `Config/DefaultGame.ini` `[OneSdkFacadeDemo]` 의 `GooglePlayPublicKey=` 에 Play Console 라이선스 키를 넣습니다. 비우면 검증하지 않습니다(보통은 서버에서 검증).
- `AppStoreProfile` — iOS 앱 정보(iOS Store Profile).
  - Bundle ID `com.mycompany.mygame`(예시 값 — 자신의 Bundle ID 로 바꿉니다), 앱 이름 `ONEsdk 애플`, 아이콘 원본 `Build/IOS/Icons/icon_AppStore_1024.png`, 자동 서명. Team ID 는 비어 있습니다 — 자신의 팀 ID 를 넣습니다.
  - 상품 표의 애플 상품 ID 칸은 `<상품 ID>_unreal`(예: `coin_pack_starter_unreal`)입니다. 자신의 App Store Connect 앱에 그 ID 로 상품을 등록하거나 칸을 고칩니다.

## 샘플 화면

화면은 Widget Blueprint 없이 C++ 로 위젯 트리를 만듭니다(`SampleScreenBase`). 맵은 엔진의 빈 맵(`/Engine/Maps/Entry`)이고, `OneSdkFacadeDemoPlayerController` 가 시작할 때 결제 서브시스템을 시작하고 홈 화면을 띄웁니다.

**결제 흐름은 화면이 아니라 `USamplePurchaseSubsystem`(GameInstance 서브시스템)에 있습니다.** 게임에 그대로 옮겨 쓸 수 있는 형태입니다.

- 앱 시작 때 `Configure` → `Connect` → 상품 조회 + 미확정 구매 처리. 상점 화면이 닫혀 있어도 앱 밖에서 끝난 구매(`OnPurchasesUpdated`)를 받습니다.
- 구매는 **지급 → 확정** 순서입니다. 지급한 구매 토큰을 저장 데이터에 적어 두므로, 확정이 실패해 같은 구매가 다시 와도 두 번 주지 않습니다.
- 같은 구매의 확정 요청은 하나만 보냅니다(구매 결과 · 구매 복원 · 앱 밖 구매가 겹쳐도).
- 보상(골드)은 상품 표의 `GoldReward` × 수량입니다. 스토어 가격이나 상품 조회 결과와 무관합니다.
- 실패는 상태(`EOneSdkPurchaseStatus`)마다 사용자 안내 문구로 바꿔 팝업을 띄우고, 오류 코드(예: `ONESTORE-12`)를 함께 보여 줍니다.
- 원스토어의 `StoreActionRequired`(10 · 11 · 1010)는 `UOneStoreExtensions::ResolveStoreAction` 으로 해결하고 요청을 다시 합니다.
- App Store 의 홍보 구매(App Store 의 앱 페이지에서 고른 상품)는 `UAppStoreExtensions::SetPromotedPurchaseHandler` 로 받아 바로 구매로 잇습니다.

**홈 (`HomeScreenWidget`)**
- BOM 버전, 빌드에 든 결제 스토어, ONEsdk 가 지금 쓰는 스토어를 보여 줍니다.
- **결제 테스트 버튼**: 「원스토어 결제 테스트」 · 「구글 결제 테스트」 · 「애플 결제 테스트」 중 **이 실행에서 ONEsdk 가 쓰는 스토어의 버튼 하나만** 보입니다(「홈으로」 · Android 뒤로 키로 돌아옴). 스토어는 빌드로 정해집니다 — Android 는 Flavor(OneStore · GooglePlay), iOS 는 App Store(`AppStoreTestScreen`). 쓸 수 있는 스토어가 없으면(에디터 · Windows 실행) 버튼 대신 안내 문구가 나옵니다.
- **Blueprint 데모 열기**: 같은 결제 흐름을 ONEsdk Blueprint 노드로 짠 화면으로 이동합니다(아래 「Blueprint 데모」).

**스토어 결제 테스트 (`OneStoreTestScreen` · `GooglePlayTestScreen` · `AppStoreTestScreen`, 공통 `StoreTestScreenBase`)**

| 섹션 | 내용 |
|---|---|
| 공통 결제 · `OneSdk.purchase` | Service Connect · 구매 복원(Query Purchases) · 구독 관리 화면 · 마지막 구독 관리 · 영수증 복사(서버 검증용 `OriginalJson` · `Signature`) · Disconnect · SDK 상세 로그. 상품 셀을 누르면 구매합니다. 셀에는 가격 / 결제 주기, 무료 체험 · 첫 결제 가격 · 보상, 보유 · 구독 중 표시가 나옵니다 |
| 구매 옵션 · `FOneSdkPurchaseParams` | 수량, 구독 변경(보유 중인 다른 구독을 새 구독으로 교체)과 변경 방식. 원스토어: 상품명 지정 · 프로모션 적용. 구글플레이: 개인 맞춤 가격 고지. 구글플레이의 기본 요금제 · 혜택 · 구매 옵션 ID 는 상품 표에 적은 값을 보냅니다. App Store: 자녀 구입 요청 테스트(샌드박스 — 구매가 승인 대기로 돌아옴). 계정 토큰(UUID)은 늘 싣습니다 |
| 원스토어 익스텐션 · `UOneStoreExtensions` | 앱 라이선스(ALC 화면) · 로그인 · 업데이트/설치 · 스토어 코드 · 설치 스토어 · 마지막 구매 payload · 월정액(AUTO) 해지 예약 / 해지 취소 |
| 구글플레이 익스텐션 · `UPlayStoreExtensions` | 마지막 구매 계정 ID(`accountId` · `profileId`) |
| App Store 익스텐션 · `UAppStoreExtensions` | 구매 복원(AppStore.sync) · 환불 요청(마지막 구매) · 마지막 구매 계정 토큰 · 결제 가능 여부 · 스토어프론트(국가) · 오퍼 코드 입력 · 가족 공유 여부 · 홍보 구매 지원 여부 · 구독 만료 · 갱신 시각 |

**Blueprint 데모 (`BlueprintDemoScreen` + `Content/Blueprints/BP_PurchaseExample`)**

결제 흐름이 Blueprint 그래프에 있습니다. 화면 틀은 다른 화면처럼 C++ 로 만들고, 버튼은 그래프의 이벤트를 부르기만 합니다. 결과는 로그에 `[Blueprint]` 로 나옵니다.

| 그래프의 이벤트 | 흐름 |
|---|---|
| `ConnectStore` | Connect → 결과 로그 |
| `QueryProducts` | Query Product Details → Show Products(로그 + 화면에 상품 버튼) |
| `PurchaseProduct` | Purchase → 구매됨이고 확정 전이면 Grant Reward → 소모성은 Consume, 그 밖은 Acknowledge → 결과 로그 |
| `QueryOwnedPurchases` | Query Purchases → 결과 로그 |

- 화면에 들어오면 상품을 조회해 상품 버튼을 만듭니다. 상품 버튼을 누르면 `PurchaseProduct` 가 실행됩니다.
- 그래프가 부르는 도우미(로그 · 지급 · 소모성 판단)는 부모 클래스 `UPurchaseExampleBase` 에 있습니다. 지급은 C++ 흐름과 같은 `USamplePurchaseSubsystem::GrantOnce` 를 씁니다.

- 화면의 스토어가 빌드에 없거나 ONEsdk 가 다른 스토어 어댑터를 쓰면(All 빌드는 원스토어) 안내만 하고 버튼이 꺼집니다. **구글 결제는 `PackageAndroid.bat GooglePlay` 빌드로, 애플 결제는 iOS 빌드로 테스트합니다.**
- 로그는 서브시스템이 모아 두므로 모든 화면이 같은 기록을 봅니다. 로그 패널의 복사 · 공유로 내보낼 수 있습니다.
- 상품 목록은 DataTable `Content/IAP/DT_Products`(행 구조 `FSampleProductRow`)입니다. 상품 ID, 스토어별 ID(다를 때만), 종류(INAPP/SUBS/AUTO), 소모성 여부, 보상(`GoldReward`), 구글플레이 요금제 · 혜택 · 구매 옵션 ID 가 들어 있습니다. 확정은 이 표의 소모성 여부로 Consume · Acknowledge 를 고릅니다.

## 프로젝트 구조

```
OneSdkFacadeDemo/
├── OneSdkFacadeDemo.uproject
├── PackageAndroid.bat               ← Flavor 별 Android 패키징
├── CleanAndroidBuildCache.bat       ← Flavor 를 바꾼 뒤 실행
├── CleanProject.bat
├── PackageIOS.sh                    ← iOS 패키징 (Mac)
├── CleanIOSBuildCache.sh · CleanProject.sh ← Mac 용 정리 스크립트
├── Build/BatchFiles/Mac/UpdateVersionAfterBuild.sh ← iOS 빌드 번호(패키징마다 1씩 증가)
├── Build/IOS/Icons/                 ← iOS 앱 아이콘 원본
├── Config/DefaultEngine.ini         ← ONEsdk 설정 · 빈 맵 · 게임 모드
├── Config/DefaultGame.ini           ← 항상 쿠킹할 폴더 · 구글플레이 공개키(선택)
├── Content/UI/                      ← 텍스처(화면이 경로로 불러온다)
├── Content/IAP/DT_Products          ← 상품 표(DataTable)
├── Content/Blueprints/BP_PurchaseExample ← Blueprint 데모의 그래프(결제 흐름)
├── Source/OneSdkFacadeDemo/
│   ├── SamplePurchaseSubsystem.*    ← 결제 흐름(연결 · 상품 · 구매 · 지급 · 확정 · 복원) — 게임에 옮겨 쓸 부분
│   ├── SampleProductRow.h           ← 상품 표의 행 구조
│   ├── IAPSaveGame.*                ← 골드 · 지급한 구매 토큰 저장
│   ├── SampleScreenBase.*           ← 코드로 만드는 화면 틀(상단 바 · 섹션 · 버튼 · 로그 · 안내 팝업 · 화면 이동)
│   ├── HomeScreenWidget.*           ← 홈
│   ├── StoreTestScreenBase.*        ← 결제 테스트 화면 공통(버튼 · 상품 셀 · 구매 옵션)
│   ├── OneStoreTestScreen.*         ← 원스토어 옵션 · 익스텐션
│   ├── GooglePlayTestScreen.*       ← 구글플레이 옵션 · 익스텐션
│   ├── AppStoreTestScreen.*         ← App Store 옵션 · 익스텐션 (iOS)
│   ├── LicenseTestScreen.*          ← 원스토어 라이선스(ALC)
│   ├── BlueprintDemoScreen.*        ← Blueprint 데모 화면(그래프의 이벤트를 부르는 버튼 · 상품 버튼)
│   ├── PurchaseExampleBase.*        ← Blueprint 그래프의 부모 클래스(이벤트 · 도우미)
│   └── OneSdkFacadeDemoGameMode.* · OneSdkFacadeDemoPlayerController.*
└── Plugins/OneSdk/                  ← 플러그인 (자세한 내용은 하위 README)
```

## 원본 샘플과 달라진 점

이 샘플은 원스토어 SDK 를 직접 부르는 `ONEstoreIAP` · `ONEstoreALC` 플러그인 샘플(`ONEstoreIapSample`)을 바탕으로 만들었습니다.

- `ONEstoreIAP` · `ONEstoreALC` 플러그인(원스토어 SDK 직접 호출) → `OneSdk` 하나(ONEsdk 바이너리 호출). 라이선스는 원스토어 확장(`UOneStoreExtensions::QueryLicense`)입니다.
- 결과는 원스토어 응답 코드 대신 중립 상태(`EOneSdkPurchaseStatus`)로 분기하고, 원래 코드는 `StoreCode` · `ErrorCode` 에 남습니다.
- 공개키는 위젯 코드가 아니라 프로젝트 설정에 둡니다.
- 연결 끊김 · 재연결은 ONEsdk 가 숨깁니다(원본은 `OnServiceDisconnected` 에서 다시 연결해야 했음).

## 참고

- 개발사용 가이드(원스토어 · 구글플레이 · App Store): [ONEsdk 언리얼 플러그인 가이드](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/unified) ([English](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/unified))
- 플러그인 상세: [Plugins/OneSdk/README_ko.md](Plugins/OneSdk/README_ko.md) ([English](Plugins/OneSdk/README.md))
- 원스토어 인앱결제 SDK v21: https://onestore-dev.gitbook.io/dev/tools/billing/v21/sdk
- 원스토어 ALC v2: https://onestore-dev.gitbook.io/dev/tools/alc/alc-application-license-checker-v2
- Google Play Billing Library: https://developer.android.com/google/play/billing/integrate
- Apple StoreKit: https://developer.apple.com/documentation/storekit

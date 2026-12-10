# OneStoreIapOssDemo

[English](README.md) | 한국어

ONE store 인앱결제와 앱 라이선스 체크(ALC)를 **Unreal Online Subsystem 표준 인터페이스**로 쓰는 샘플입니다. 플러그인은 `Plugins/OnlineSubsystemONEstore`에 있습니다(플러그인 README 참고). 결제 흐름은 표준 인터페이스만 쓰고, 표준에 자리가 없는 원스토어 기능만 `IONEstoreCommerceExtensions`로 부릅니다(`WITH_ONESTORE_ONLINE`으로 감싸 Google Play 빌드에서는 빠집니다).

두 가지 데모가 들어 있고, 앱 안에서 서로 오갈 수 있습니다.

| 맵 | 방식 | 보여 주는 것 |
|---|---|---|
| `/Game/Maps/L_CppOss` (시작 맵) | C++ 위젯 | `IOnlineStoreV2` / `IOnlinePurchase` / `IOnlineIdentity` / `IOnlineExternalUI` / `IOnlineEntitlements`로 상품 조회 → 구매 → 지급 → Finalize → 복원 → 로그인 → 구독 관리 → 앱 라이선스 확인 |
| `/Game/Maps/L_BlueprintStock` | Blueprint | 엔진 기본 In-App Purchase 노드 4개만으로 같은 흐름 (플러그인 고유 노드 0개) |

## 요구 사항

- Unreal Engine 5.8, Visual Studio 2022, Android SDK / NDK r27 / JDK
- ONE store 앱이 설치·로그인된 Android 기기
- 개발자센터: 자신의 앱(샘플의 패키지 네임 `com.mycompany.mygame` 은 예시 값이고 라이선스 키는 비어 있습니다 — 자신의 앱 값을 넣습니다), 인앱 상품 `coin_pack_starter` `coin_pack_small` `coin_pack_medium` `coin_pack_large` `coin_pack_mega`, 구독 상품 `sub_char_allpass` `sub_char_warden` `sub_char_drifter` `sub_char_hopper`(ONEsdk 샘플 `onesdk_facade`와 같은 상품), 단말 계정을 **인앱결제 테스트 ID**와 **ALC 테스트 관리** 테스터로 등록

## 실행

1. `OneStoreIapOssDemo.uproject` → Generate Visual Studio project files → Development Editor 빌드.
2. **Project Settings › Plugins › ONE store Online Subsystem**에서 `License Key`(개발자센터 라이선스 키)와 `bEnableAppLicenseCheck`를 확인합니다. 값을 바꾸면 재패키징이 필요합니다.
3. Android 패키징(Development, ASTC, cook-by-the-book) → 기기 설치 → 실행. 시작 맵은 `L_CppOss`입니다.
   - 같은 설정 페이지 맨 위 **Store Profiles**에서 스토어별 패키지명, 앱 이름, 아이콘, 서명, 버전을 관리합니다. *Apply Store*로 스토어를 바꾸고, *Build Test APK* / *Build Release AAB*로 패키징합니다(Google Play 빌드에서는 원스토어 플러그인을 뺍니다). CI에서는 `Plugins/OnlineSubsystemONEstore/Scripts/PackageForStore.bat <ONEstore|GooglePlay> <uproject> -StoreProfile`을 씁니다([명령줄 · CI 빌드](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem/editor/command-line)).

에디터나 Windows 실행(`-game`)에는 원스토어 서브시스템이 없습니다. 엔진의 NULL 서브시스템이 대신 잡혀 가짜 상품 5개가 보이고, 구매는 완료되지 않으며, 원스토어 기능 버튼은 꺼집니다. 화면 구성과 호출 흐름은 여기서 볼 수 있고, 실제 결제 흐름은 Android 단말에서 확인합니다.

## C++ 데모 (`L_CppOss`)

맵에 GameMode 지정이 없어 프로젝트 기본값(`SampleGameMode` → `SamplePlayerController`)이 `UOssStoreTestScreen`을 띄웁니다. 화면 구성은 ONEsdk 샘플(`onesdk_facade`)의 원스토어 화면과 같고, 위젯 트리는 모두 코드로 만듭니다(`SampleScreenBase` — 배경, 상단 바, 섹션, 2열 버튼 격자, 하단 로그). 화면 문자열은 `LOCTEXT`(원문 한국어)라서 로컬라이제이션 타깃을 추가하면 번역할 수 있고, 로그 줄은 영어로 둡니다.

**원스토어 결제 테스트** (`OssStoreTestScreen.cpp`) — 제목 아래에 사용 중인 Online Subsystem(`ONESTORE`)을 표시합니다.

| 섹션 · 버튼 | 호출하는 API |
|---|---|
| 인앱 결제 · 화면 진입 / **서비스 연결** | `IOnlineStoreV2::QueryOffersById` → `GetOffers` (연결은 서브시스템이 첫 요청 때 합니다) → 이어서 미완료 구매 처리. 연결된 뒤에는 버튼이 **상품 새로고침**으로 바뀌어 같은 조회를 다시 합니다 |
| 인앱 결제 · **구매 내역 조회 · 처리** | `IOnlinePurchase::QueryReceipts` → `GetReceipts` → 미지급 영수증 지급 + `FinalizePurchase` |
| 인앱 결제 · **로그인** | `IOnlineExternalUI::ShowLoginUI` — 원스토어에서는 `IOnlineIdentity::Login`(로그인이 필요하면 `launchSignInFlow`) |
| 인앱 결제 · **구독 관리** | `IOnlineExternalUI::ShowStoreUI` — 원스토어 구독 관리 화면. 닫히면 구매 내역을 다시 조회합니다 |
| 인앱 결제 · 상품 셀(관리형 · 구독형) | `IOnlinePurchase::Checkout`(`AdditionalCheckoutProperties["developerPayload"]`) → 상품 표의 `GoldReward`만큼 골드 지급 → `FinalizePurchase(User, TransactionId, ValidationInfo)` |
| 원스토어 기능 · **앱 라이선스 (ALC)** | ALC 화면을 엽니다(아래) |
| 원스토어 기능 · **업데이트 · 설치** | `LaunchUpdateOrInstall` |
| 원스토어 기능 · **스토어 코드 (S2S)** | `QueryStoreInfo` |
| 원스토어 기능 · **설치 스토어** | `GetStoreType` |
| 원스토어 기능 · **마지막 구매 Payload** | 마지막 영수증 `ValidationInfo`의 `purchaseData`(Base64 JSON)에서 `developerPayload` |
| 원스토어 기능 · **마지막 구독 관리** | `LaunchManageSubscription(마지막 구독의 purchaseToken)` |
| Blueprint 데모 · **Blueprint 데모 열기** | `OpenLevel("/Game/Maps/L_BlueprintStock")` |
| (자동) | `OnUnexpectedPurchaseReceipt` — 앱 밖에서 완료된 구매를 받으면 지급 |
| (자동) | `IONEstoreCommerceExtensions::OnFinalizeComplete` — Consume / Acknowledge 결과를 로그에 표시(`[Finalize] consume OK …`) |

**앱 라이선스 (ALC)** (`OssLicenseTestScreen.cpp`) — 별도 화면, **홈으로** 또는 Android 뒤로 가기로 돌아갑니다.

| 버튼 | 호출하는 API |
|---|---|
| **라이선스 확인** / **Strict 라이선스 확인** | `IONEstoreCommerceExtensions::QueryAppLicense(bStrict, bForceRefresh=true)` (`queryLicense` / `strictQueryLicense`) — 라이선스 · 서명 원문 표시 |
| **Entitlements · CanPlay 확인** | `IOnlineEntitlements::QueryEntitlements(User, "onestore")` + `IOnlineIdentity::GetUserPrivilege(CanPlay)` |

### 상품 표와 상품 셀

상품 목록은 DataTable `Content/IAP/DT_Products`(행 구조 `FOssProductRow`)입니다. 게임에서도 이렇게 상품 표를 두고, 스토어가 주지 않는 게임 데이터를 같은 행에 둡니다.

| 열 | 내용 |
|---|---|
| `ProductId` | 스토어 콘솔에 등록한 상품 ID |
| `ONEstoreProductId` / `GooglePlayProductId` | 그 스토어에서 ID가 다를 때만 |
| `Type` | `INAPP`(Finalize 때 Consume) / `SUBS`(Acknowledge). `FinalizePurchase`에 소모성 인자가 없어 서브시스템이 상품 종류로 정합니다 |
| `GoldReward` | 구매 한 건에 주는 골드. 보상은 스토어 가격에서 계산하지 않습니다(통화마다 값이 다르고 콘솔에서 바뀔 수 있습니다) |
| `Icon` | 상품 셀에 넣을 그림 |

행 순서대로 셀이 놓입니다. 표를 처음부터 다시 만들려면 `Content/Python/create_product_table.py`를 실행합니다.

상품 셀은 Widget Blueprint `/Game/UI/ProductItemCell`(부모 `UOssProductCellBase`)입니다. 위젯은 이름으로 연결되고 모두 선택 사항입니다: `TextBlock_Title`, `TextBlock_Price`(`1,200원`, 구독은 `9,900원 / 월`), `Image_Thumbnail`, `Button_Item`, `Badge_Owned`.

구독은 영수증에 있는 동안 보유한 것으로 봅니다. 보유한 구독의 셀에는 **구독 중** 배지가 붙고, 그 셀을 눌러도 결제를 시작하지 않습니다(변경·해지는 **구독 관리**에서). 이미 Acknowledge된 구독에는 `FinalizePurchase`를 다시 부르지 않습니다. 지급 여부는 로컬 `IAPSaveGame`(골드 + 지급 완료 purchaseToken)에만 기록합니다.

원스토어 플러그인이 빠진 Google Play 빌드에서는 원스토어 기능 섹션 대신 안내 문구가 나옵니다.

## Blueprint 데모 (`L_BlueprintStock`)

C++ 화면의 **Blueprint 데모 열기**로 들어가고, **C++ 데모로 돌아가기**로 나옵니다. 맵의 GameMode(`BP_StockGameMode` → `BP_StockPlayerController`)가 `WBP_StockNodesTest`를 띄웁니다. 그래프는 엔진 기본 노드만 씁니다. 그래서 원스토어 플러그인이 빠진 Google Play 패키지에서도 같은 화면이 열립니다.

엔진 기본 노드는 로그인된 플레이어가 있어야 스토어를 호출합니다. 원스토어 빌드에서는 플러그인이 로그인 없이 플레이어 ID를 주므로 바로 동작합니다. Google Play 패키지에서는 Play Games Services에 로그인하기 전까지 조회와 구매가 실패합니다(logcat에 `Invalid UniqueNetId`). 그동안 C++ 화면의 Blueprint 데모 칸에 안내가 나오고, 이 화면의 실패 로그에도 이유가 표시됩니다. 이 샘플에는 Play Games Services 설정이 없어, 로그인한 뒤의 동작은 확인하지 않았습니다. C++ 화면은 스토어 인터페이스를 직접 호출하므로 로그인 없이 동작합니다.

| 버튼 | 노드 |
|---|---|
| **상품 조회** | **Read In App Purchase Information2**(Product Identifiers: 위 9개) → On Success: `Offers`를 변수에 담고 `Offer Id`, `Price Text`를 로그에 표시 |
| **이전** / **다음** | 조회한 상품 중 하나를 고릅니다(`Title`, `Price Text` 표시) |
| **선택한 상품 구매** | **Start an In-App Purchase**(Product Identifier) → On Success: 지급 후 **Finalize In-App Purchase Transaction**(Receipt 그대로 연결) |
| **구매 내역 조회 · 처리** | **Query for Owned In-App Products** → On Success: `Validation Info`가 비어 있지 않은 Receipt마다 지급 후 Finalize |

지급은 로그 한 줄로 대신합니다(실제 게임에서는 여기서 서버 검증과 지급을 합니다). 원스토어 전용 프로젝트라면 같은 그래프에 `Is ONEstore Ready`, `Get ONEstore Store Type`, `Check ONEstore App License` 같은 플러그인 노드를 더할 수 있습니다([IONEstoreCommerceExtensions](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem/onestore/extensions)).

## 확인 포인트 (logcat `-s UE`)

```
LogOnline: OSS: Created online subsystem instance for: ONESTORE
LogOnline: OSS: ONEstore: onSetupFinished RESULT_OK(0) 성공                         ← 연결
LogOnlineStoreV2: OSS: FOnlineStoreONEstoreV2: 9/9 offers found                     ← 상품
LogONEstoreSample: OssStoreTestScreen: [Purchase] Success - TransactionId: ...      ← 구매 (취소 시 Canceled by the user)
LogONEstoreSample: OssStoreTestScreen: [Finalize] consume OK (...)                  ← Consume / Acknowledge 결과
LogOnlineEntitlement: OSS: ONEstore: QueryEntitlements -> GRANTED ...               ← 앱 라이선스
LogONEstoreSample: OssLicenseTestScreen: [Entitlements] GetUserPrivilege(CanPlay) -> allowed (0x0)
```

콘솔 명령(엔진 `ONLINE` 접두 필수): `ONLINE ONESTORE STATUS | DUMPRECEIPTS | STORETYPE | LICENSE [STRICT]`. 단말에서는 `UECommandLine.txt`의 `-ExecCmds`로 실행할 수 있습니다.

## 문서

영문판이 기본이고 한글판은 `_ko`가 붙은 파일입니다. 개발사용 가이드는 원스토어 개발자 문서에 게시되어 있습니다([한글](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem) · [영문](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem)).

| 문서 | 내용 | 영문 | 한글 |
|---|---|---|---|
| 플러그인 README | 표준 인터페이스 대응, 모듈 구성, 가이드 찾아보기, 주의 | [README.md](Plugins/OnlineSubsystemONEstore/README.md) | [README_ko.md](Plugins/OnlineSubsystemONEstore/README_ko.md) |
| 개발사용 가이드 | 새 게임에 붙이는 절차, 설정, BP/C++, 서버 검증, ALC, 패키징 | [Guide](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem) | [가이드](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem) |
| Google Play → ONE store 전환 | 기존 GooglePlay 인앱결제 게임의 전환·병행 출시 | [Migrating from Google Play](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem/migration/migration-google-play) · [Building for both stores](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem/migration/dual-store-build) | [Google Play 에서 전환](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem/migration/migration-google-play) · [두 스토어 병행 빌드](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem/migration/dual-store-build) |

## 주의

- 샘플은 서명 키스토어 `Build/Android/release.jks`(별칭 `mygame`)로 설정돼 있고, 이 파일은 저장소에 없습니다(`.gitignore`의 `*.jks`). 자신의 키스토어를 `Build/Android`에 두고 Store Profiles의 *Key Store* · *Key Alias*를 고칩니다.
- 키스토어 비밀번호도 커밋하지 않습니다. `Config/UserEngine.ini`(`.gitignore`의 `Config/User*.ini`)에 스토어별로 둡니다(Store Profiles › Signing Passwords › *Open UserEngine.ini*가 빈 섹션을 만들어 줍니다). *Apply Store*와 Build 버튼이 그 스토어 값을 같은 파일의 Android 섹션으로 복사하고, UBT는 이 파일을 설정 계층의 마지막 층으로 읽어 `DefaultEngine.ini`의 빈 값을 덮어씁니다.
  ```ini
  [ONEstoreSigning.ONEstore]
  KeyStorePassword=...
  KeyPassword=...

  [ONEstoreSigning.GooglePlay]
  KeyStorePassword=...
  KeyPassword=...
  ```
  Project Settings › Android에서 비밀번호를 입력하면 에디터가 `DefaultEngine.ini`에 저장합니다. 그 상태에서는 *Release Check*가 오류로 표시하고, *Apply Store*를 누르면 값이 비워집니다.
- `onSetupFinished RESULT_SECURITY_ERROR(12) 비정상 앱에서 결제가 요청되었습니다` → ONE store 측 앱 검증 실패입니다. 단말 계정을 개발자센터 인앱결제 **테스트 ID(Sandbox)** 로 등록하거나, 이 키스토어로 서명한 APK를 개발자센터에 등록하세요. 조치 후 앱 재시작 없이 **서비스 연결**만 누르면 재연결합니다.
- **라이선스 확인**이 **DENIED**(SDK 로그 `is not valid license and signature`) → 단말 계정을 개발자센터 **ALC 테스트 관리**에 테스터로 등록하세요(인앱결제 테스트 ID와 별개). 등록 후 재빌드 없이 버튼만 다시 누르면 GRANTED가 됩니다.
- 실제 게임은 지급 판단을 서버에서 해야 합니다 — 영수증 `ValidationInfo`의 `purchaseData` + `signature`를 서버에서 검증하고 `purchaseToken` 기준으로 지급을 기록하세요([서버 구매 검증](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem/purchase/server-verification)).

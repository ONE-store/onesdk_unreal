# OneStoreIapOssDemo

English | [한국어](README_ko.md)

A sample that uses ONE store in-app purchase and the App License Checker (ALC) through the **standard Unreal Online Subsystem interfaces**. The plugin is in `Plugins/OnlineSubsystemONEstore` (see the plugin README). The payment flow uses only the standard interfaces; ONE store features that the standard has no place for go through `IONEstoreCommerceExtensions` (wrapped in `WITH_ONESTORE_ONLINE`, so they are left out of Google Play builds).

There are two demos, and you can switch between them inside the app.

| Map | How | What it shows |
|---|---|---|
| `/Game/Maps/L_CppOss` (start map) | C++ widgets | Query products → buy → grant → finalize → restore → sign in → manage subscriptions → check the app license, through `IOnlineStoreV2` / `IOnlinePurchase` / `IOnlineIdentity` / `IOnlineExternalUI` / `IOnlineEntitlements` |
| `/Game/Maps/L_BlueprintStock` | Blueprint | The same flow with only the four engine In-App Purchase nodes (no plugin-specific node) |

## Requirements

- Unreal Engine 5.8, Visual Studio 2022, Android SDK / NDK r27 / JDK
- An Android device with the ONE store app installed and signed in
- Developer Center: your own app (the sample's package name `com.mycompany.mygame` is an example value and its license key is empty — enter your own app's values), in-app products `coin_pack_starter` `coin_pack_small` `coin_pack_medium` `coin_pack_large` `coin_pack_mega`, subscriptions `sub_char_allpass` `sub_char_warden` `sub_char_drifter` `sub_char_hopper` (the same products as the ONEsdk sample, `onesdk_facade`), and the device account registered as an **in-app purchase test ID** and as a tester under **ALC test management**

## Running

1. `OneStoreIapOssDemo.uproject` → Generate Visual Studio project files → build Development Editor.
2. Check `License Key` (the Developer Center license key) and `bEnableAppLicenseCheck` in **Project Settings › Plugins › ONE store Online Subsystem**. Changing them requires repackaging.
3. Package for Android (Development, ASTC, cook-by-the-book) → install on the device → run. The start map is `L_CppOss`.
   - **Store Profiles** at the top of the same settings page holds the package name, app name, icon, signing key and version per store. *Apply Store* switches the store, and *Build Test APK* / *Build Release AAB* package it (Google Play builds leave the ONE store plugin out). For CI use `Plugins/OnlineSubsystemONEstore/Scripts/PackageForStore.bat <ONEstore|GooglePlay> <uproject> -StoreProfile` ([Command-line and CI builds](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem/editor/command-line)).

The editor and a Windows run (`-game`) have no ONE store subsystem. The engine's NULL subsystem is picked instead: five fake offers show, purchases do not complete, and the ONE store buttons are disabled. Screens and call flow can be looked at there; test real purchase flows on an Android device.

## C++ demo (`L_CppOss`)

The map has no GameMode override, so the project default (`SampleGameMode` → `SamplePlayerController`) shows `UOssStoreTestScreen`. The layout is the same as the ONE store screen of the ONEsdk sample (`onesdk_facade`), and the widget tree is built in code (`SampleScreenBase` — background, top bar, sections, two-column button grid, log at the bottom). Texts on the screen are `LOCTEXT` with Korean source text, so adding a localization target translates them; log lines stay English.

**원스토어 결제 테스트** (`OssStoreTestScreen.cpp`) — the line under the title shows the Online Subsystem in use (`ONESTORE`).

| Section · button | API called |
|---|---|
| 인앱 결제 · on opening the screen / **서비스 연결** | `IOnlineStoreV2::QueryOffersById` → `GetOffers` (the subsystem connects on the first request) → then handles unfinished purchases. Once connected the button reads **상품 새로고침** and runs the same query again |
| 인앱 결제 · **구매 내역 조회 · 처리** | `IOnlinePurchase::QueryReceipts` → `GetReceipts` → grants receipts not granted yet + `FinalizePurchase` |
| 인앱 결제 · **로그인** | `IOnlineExternalUI::ShowLoginUI` — on ONE store this is `IOnlineIdentity::Login` (`launchSignInFlow` when a sign-in is needed) |
| 인앱 결제 · **구독 관리** | `IOnlineExternalUI::ShowStoreUI` — the ONE store subscription management screen. Purchases are queried again when it closes |
| 인앱 결제 · product cells (managed · subscription) | `IOnlinePurchase::Checkout` (`AdditionalCheckoutProperties["developerPayload"]`) → grants the `GoldReward` of the product table → `FinalizePurchase(User, TransactionId, ValidationInfo)` |
| 원스토어 기능 · **앱 라이선스 (ALC)** | Opens the ALC screen (below) |
| 원스토어 기능 · **업데이트 · 설치** | `LaunchUpdateOrInstall` |
| 원스토어 기능 · **스토어 코드 (S2S)** | `QueryStoreInfo` |
| 원스토어 기능 · **설치 스토어** | `GetStoreType` |
| 원스토어 기능 · **마지막 구매 Payload** | `developerPayload` from `purchaseData` (Base64 JSON) in the last receipt's `ValidationInfo` |
| 원스토어 기능 · **마지막 구독 관리** | `LaunchManageSubscription(purchaseToken of the last subscription)` |
| Blueprint 데모 · **Blueprint 데모 열기** | `OpenLevel("/Game/Maps/L_BlueprintStock")` |
| (automatic) | `OnUnexpectedPurchaseReceipt` — grants a purchase that completed outside the app |
| (automatic) | `IONEstoreCommerceExtensions::OnFinalizeComplete` — logs the consume / acknowledge result (`[Finalize] consume OK …`) |

**앱 라이선스 (ALC)** (`OssLicenseTestScreen.cpp`) — a separate screen; **홈으로** or the Android back key returns.

| Button | API called |
|---|---|
| **라이선스 확인** / **Strict 라이선스 확인** | `IONEstoreCommerceExtensions::QueryAppLicense(bStrict, bForceRefresh=true)` (`queryLicense` / `strictQueryLicense`) — shows the raw license and signature |
| **Entitlements · CanPlay 확인** | `IOnlineEntitlements::QueryEntitlements(User, "onestore")` + `IOnlineIdentity::GetUserPrivilege(CanPlay)` |

### Product table and product cell

The product list is the DataTable `Content/IAP/DT_Products` (row struct `FOssProductRow`). A game can keep its products the same way, with the game data the store does not provide in the same row.

| Column | Meaning |
|---|---|
| `ProductId` | Product ID registered in the store consoles |
| `ONEstoreProductId` / `GooglePlayProductId` | Only when that store uses a different ID |
| `Type` | `INAPP` (consumed on finalize) / `SUBS` (acknowledged). `FinalizePurchase` has no consumable argument, so the subsystem decides from the product type |
| `GoldReward` | Gold given for one purchase. A reward is never derived from the store price (prices differ per currency and can change in the console) |
| `Icon` | Picture on the product cell |

Cells follow the row order. To rebuild the table from scratch run `Content/Python/create_product_table.py`.

The product cell is the Widget Blueprint `/Game/UI/ProductItemCell` (parent `UOssProductCellBase`). Widgets are bound by name and all of them are optional: `TextBlock_Title`, `TextBlock_Price` (`1,200원`, `9,900원 / 월` for a subscription), `Image_Thumbnail`, `Button_Item`, `Badge_Owned`.

A subscription counts as owned while it is in the receipts. The cell of an owned subscription shows the **구독 중** badge, and pressing it does not start a checkout (change or cancel it under **구독 관리**). `FinalizePurchase` is not called again for a subscription that is already acknowledged. What was granted is recorded only in the local `IAPSaveGame` (gold + granted purchase tokens).

In a Google Play build, where the ONE store plugin is left out, the ONE store section shows a notice instead.

## Blueprint demo (`L_BlueprintStock`)

**Blueprint 데모 열기** on the C++ screen opens it, and **C++ 데모로 돌아가기** returns. The map's GameMode (`BP_StockGameMode` → `BP_StockPlayerController`) shows `WBP_StockNodesTest`. The graph uses engine nodes only, so the same screen also opens in a Google Play package without the ONE store plugin.

The engine nodes call the store only for a signed-in player. In a ONE store build the plugin provides a player ID without a sign-in, so they work right away. In a Google Play package the queries and purchases fail until the player signs in to Play Games Services (logcat shows `Invalid UniqueNetId`). Until then the Blueprint demo section of the C++ screen shows a notice, and the failure lines on this screen name the cause. This sample has no Play Games Services setup, so the behavior after a sign-in was not checked. The C++ screen calls the store interfaces directly and works without a sign-in.

| Button | Nodes |
|---|---|
| **상품 조회** | **Read In App Purchase Information2** (Product Identifiers: the nine above) → On Success: stores `Offers` in a variable and logs `Offer Id` and `Price Text` |
| **이전** / **다음** | Picks one of the queried products (shows `Title` and `Price Text`) |
| **선택한 상품 구매** | **Start an In-App Purchase** (Product Identifier) → On Success: grant, then **Finalize In-App Purchase Transaction** (the receipt as it is) |
| **구매 내역 조회 · 처리** | **Query for Owned In-App Products** → On Success: for each receipt with a non-empty `Validation Info`, grant and finalize |

Granting is a log line here (a real game validates on its server and grants at that point). A ONE store-only project can add plugin nodes such as `Is ONEstore Ready`, `Get ONEstore Store Type` and `Check ONEstore App License` to the same graph (see [IONEstoreCommerceExtensions](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem/onestore/extensions)).

## What to check (logcat `-s UE`)

```
LogOnline: OSS: Created online subsystem instance for: ONESTORE
LogOnline: OSS: ONEstore: onSetupFinished RESULT_OK(0) 성공                         ← connected
LogOnlineStoreV2: OSS: FOnlineStoreONEstoreV2: 9/9 offers found                     ← products
LogONEstoreSample: OssStoreTestScreen: [Purchase] Success - TransactionId: ...      ← purchase (Canceled by the user when cancelled)
LogONEstoreSample: OssStoreTestScreen: [Finalize] consume OK (...)                  ← consume / acknowledge result
LogOnlineEntitlement: OSS: ONEstore: QueryEntitlements -> GRANTED ...               ← app license
LogONEstoreSample: OssLicenseTestScreen: [Entitlements] GetUserPrivilege(CanPlay) -> allowed (0x0)
```

Console commands (the engine's `ONLINE` prefix is required): `ONLINE ONESTORE STATUS | DUMPRECEIPTS | STORETYPE | LICENSE [STRICT]`. On a device, run them with `-ExecCmds` in `UECommandLine.txt`.

## Documents

English is the default; Korean files end with `_ko`. The developer guide is published in the ONE store developer documentation ([English](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem), [Korean](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem)).

| Document | Content | English | Korean |
|---|---|---|---|
| Plugin README | Standard interface mapping, modules, where to look in the guide, notes | [README.md](Plugins/OnlineSubsystemONEstore/README.md) | [README_ko.md](Plugins/OnlineSubsystemONEstore/README_ko.md) |
| Developer guide | Adding the plugin to a new game: settings, BP/C++, server validation, ALC, packaging | [Guide](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem) | [가이드](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem) |
| Google Play → ONE store migration | Moving an existing Google Play IAP game, or shipping to both stores | [Migrating from Google Play](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem/migration/migration-google-play) · [Building for both stores](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem/migration/dual-store-build) | [Google Play 에서 전환](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem/migration/migration-google-play) · [두 스토어 병행 빌드](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem/migration/dual-store-build) |

## Notes

- The sample is set up for the signing keystore `Build/Android/release.jks` (alias `mygame`), which is not in the repository (`*.jks` in `.gitignore`). Put your own keystore in `Build/Android` and set *Key Store* and *Key Alias* in Store Profiles.
- Keystore passwords are not committed either. Keep them per store in `Config/UserEngine.ini` (`Config/User*.ini` in `.gitignore`); Store Profiles › Signing Passwords › *Open UserEngine.ini* creates the empty sections. *Apply Store* and the Build buttons copy that store's values to the Android section of the same file, and UBT reads this file as the last config layer, over the empty values in `DefaultEngine.ini`.
  ```ini
  [ONEstoreSigning.ONEstore]
  KeyStorePassword=...
  KeyPassword=...

  [ONEstoreSigning.GooglePlay]
  KeyStorePassword=...
  KeyPassword=...
  ```
  Typing a password in Project Settings › Android makes the editor save it to `DefaultEngine.ini`. *Release Check* reports that as an error, and *Apply Store* empties the values.
- `onSetupFinished RESULT_SECURITY_ERROR(12) 비정상 앱에서 결제가 요청되었습니다` → ONE store rejected the app. Register the device account as an in-app purchase **test ID (Sandbox)** in the Developer Center, or register an APK signed with this keystore there. After that, **서비스 연결** reconnects without restarting the app.
- **라이선스 확인** answers **DENIED** (SDK log `is not valid license and signature`) → register the device account as a tester under **ALC test management** in the Developer Center (separate from the in-app purchase test ID). After that the button answers GRANTED without a rebuild.
- A real game decides grants on its server: validate `purchaseData` + `signature` from the receipt's `ValidationInfo` there and record the grant by `purchaseToken` ([Server-side purchase verification](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem/purchase/server-verification)).

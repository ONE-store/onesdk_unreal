# OneSdkFacadeDemo

English | [한국어](README_ko.md)

An Unreal Engine 5 sample that integrates ONE store, Google Play and App Store (iOS) in-app purchase, and the ONE store license check (ALC), through the Unreal plugin **ONEsdk** (`Plugins/OneSdk`).
The plugin wraps the native ONEsdk (`OneSdk.purchase`) binaries, and the purchase code uses a store-neutral model.

The game code (`Source/`) does not know the store. One build option changes what goes into the APK.

| Build option (Flavor) | Purchase features in the APK |
|---|---|
| `OneStore` | ONE store purchase and license only |
| `GooglePlay` | Google Play purchase only |
| `All` | Both — the ONEsdk core decides which adapter is used |

An iOS build contains App Store purchase whatever the Flavor is (ONEsdk iOS bundled with the plugin, StoreKit 2).

## Requirements

- **Unreal Engine 5.8** (5.8.4 or later for iOS builds)

**Android builds**

- Windows, Visual Studio 2022 (Game development with C++ workload)
- The UE 5.8 Android build environment (Android SDK/NDK, JDK)
- Test device: the ONE store app for a ONE store build; for a Google Play build, the Play Store and an app and products registered in the Play Console

**iOS builds**

- A Mac with Xcode 27 or later (checked with macOS 27.2 and Xcode 27.2)
- An Apple Developer Program team. Enter the team ID in *iOS Store Profile > Team ID*, and sign in to Xcode with an account of that team (automatic signing, *Xcode > Settings > Accounts*)
- Test device: iOS 15 or later and a sandbox tester account. Register the products in your own App Store Connect app

## ONEsdk binaries

For Android builds, Gradle downloads the ONEsdk binaries (`com.onestorecorp.onesdk:*`) from Maven Central. When `OneSdkMavenUrl=` in `Config/DefaultEngine.ini` is empty, Maven Central is used, and no repository or account setup is needed. Enter a URL only when you use a separate repository such as your own mirror (see [ONEsdk settings](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/unified/editor/settings)).

iOS builds do not need a repository. The ONEsdk iOS frameworks (`1.0.1`) are in `Source/ThirdParty/OneSdkIOS` of the plugin.

## Changing the build option (Android)

**Option 1 — editor**: in *Project Settings > Plugins > ONEsdk > Android Store Profiles*, pick the store with **Apply Store** (`ONE store`, `Google Play`, `Both (test)`), then press **Build Test APK** (a Development APK for testing on a device) or **Build Release AAB** (a Shipping AAB for uploading to the store). The output is in `Build/Packages/<Flavor>-<Development|Shipping>/`. The buttons are described in [Android Store Profiles and applying a store](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/unified/editor/store-profiles) and [Release checks and packaging](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/unified/editor/build) in the guide.

**Option 2 — packaging script** (builds an APK per Flavor without changing `DefaultEngine.ini`; close the editor first):

```bat
PackageAndroid.bat OneStore              :: ONE store only
PackageAndroid.bat GooglePlay            :: Google Play only
PackageAndroid.bat OneStore Shipping     :: AAB for uploading to ONE store
PackageAndroid.bat All                   :: both (test APK only)
```

There is also one batch file per Flavor that does the same: `PackageAndroid_OneStore.bat`, `PackageAndroid_GooglePlay.bat`, `PackageAndroid_All.bat` (the argument is `Development` (default, test APK) or `Shipping` (AAB for upload); `All` supports Development only).

The output is in `Build\Packages\<Flavor>-<Config>\`. If the engine is not in the default location, run `set UE_ROOT=D:\UE_5.8` first.

The line `OneSdk: Flavor=OneStore (ONEstore=True, GooglePlay=False, AppStore=False)` in the build log shows the configuration that was applied. The first line of the on-screen log in the app (`[Build] Stores in this build: …`) shows it too.

## iOS builds (Mac)

**Option 1 — editor**: in *Project Settings > Plugins > ONEsdk > iOS Store Profile*, edit the profile, then press **Build iOS Test App** (output: `Build/Packages/AppStore-Development/IOS/OneSdkFacadeDemo.app`) or **Build iOS Release Archive** (output: the Xcode archives folder, `~/Library/Developer/Xcode/Archives/<date>/`). The two buttons are enabled only in the Mac editor. They are described in [iOS Store Profile](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/unified/editor/ios-store-profile) in the guide.

**Option 2 — packaging script** (close the editor first):

```bash
./PackageIOS.sh              # app for testing on a device
./PackageIOS.sh Shipping     # archive for uploading to the App Store
```

If the engine is not in the default location (`/Users/Shared/Epic Games/UE_5.8`), run `UE_ROOT=<path> ./PackageIOS.sh`.

- The line `OneSdk: Flavor=… (ONEstore=False, GooglePlay=False, AppStore=True)` in the build log shows that it is an App Store build.
- The build number goes up by one with every packaging (`Build/BatchFiles/Mac/UpdateVersionAfterBuild.sh`). The counter file (`Build/IOS/<project folder name>.PackageVersionCounter`) is separate on each PC and is not committed.
- Installing on a device: `xcrun devicectl device install app --device <device ID> Build/Packages/AppStore-Development/IOS/OneSdkFacadeDemo.app`
- Upload to App Store Connect (TestFlight) with the Xcode Organizer or an App Store Connect API key — see "4. Upload to App Store Connect" in [Command-line and CI builds](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/unified/editor/command-line).
- Cleaning build output: `./CleanIOSBuildCache.sh` (iOS build cache only), `./CleanProject.sh` (the whole project).

## Store settings

`Config/DefaultEngine.ini` `[/Script/OneSdk.OneSdkSettings]`

The package names and Bundle ID in the sample are example values (`com.mycompany.mygame`), and the ONE store license key is empty. To test purchases, enter your own app's values, and either register products with the same product IDs or edit the product table (`Content/IAP/DT_Products`).

- `OneStorePublicKey` — the ONE store Developer Center license key. It is empty in the sample — enter your own app's key (Release Check reports an error while it is empty). It is used for purchase signature verification and the license check.
- `OneSdkMavenUrl`, `OneSdkVersion` — the ONEsdk repository (empty = Maven Central) and the BOM version.
- `OneStoreProfile`, `GooglePlayProfile` — package name, app name and icon per store. The Apply Store buttons and `PackageAndroid.bat` use these values.
- The package name differs per store.
  - For ONE store (`OneStore`, `All`): `com.mycompany.mygame`
  - For Google Play (`GooglePlay`): `com.mycompany.mygame.play`
  - To test purchases, an app with each package name and the same product IDs must be registered in the ONE store Developer Center and the Play Console.
- The signing key is set to `Build/Android/release.jks` (alias `mygame`) for both builds. This keystore is not in the repository — put your own keystore in `Build/Android` and change `Key Store` and `Key Alias` in the profiles. Even when both stores use the same keystore, the passwords go under `[OneSdkSigning.OneStore]` and `[OneSdkSigning.GooglePlay]` in `Config/UserEngine.ini` (not committed), each with `KeyStorePassword=` and `KeyPassword=`. **Open UserEngine.ini** under *Android Store Profiles > Signing Passwords* creates the empty sections and opens the file.
- The app name and icon differ per store as well (Android Store Profiles).
  - ONE store (`OneStore`, `All`): `ONEsdk 원스토어`, icon `Build/Android/Icons/icon_OneStore_1024.png` (marked `O` in the corner)
  - Google Play: `ONEsdk 구글`, icon `Build/Android/Icons/icon_GooglePlay_1024.png` (marked `G` in the corner)
  - When a store is applied, icons for each resolution are made from the source image and written over `Build/Android/res`.
- The version is per store too (`Version Code`, `Version Name`, `Target Sdk Version` in Android Store Profiles). targetSdk is 34 for ONE store and 36 for Google Play. When you upload a new build to a store, raise the `Version Code` of that store's profile (it must be higher than the one already in the store).
- To verify Google Play purchase signatures on the device as well, put the Play Console license key in `GooglePlayPublicKey=` under `[OneSdkFacadeDemo]` in `Config/DefaultGame.ini`. When it is empty, nothing is verified on the device (verification is normally done on a server).
- `AppStoreProfile` — the iOS app information (iOS Store Profile).
  - Bundle ID `com.mycompany.mygame` (an example value — replace it with your own Bundle ID), app name `ONEsdk 애플`, icon source `Build/IOS/Icons/icon_AppStore_1024.png`, automatic signing. Team ID is empty — enter your own team ID.
  - The Apple product ID column of the product table holds `<product ID>_unreal` (for example `coin_pack_starter_unreal`). Register products with those IDs in your own App Store Connect app, or change the column.

## Sample screens

The screens build their widget tree in C++, without Widget Blueprints (`SampleScreenBase`). The map is the engine's empty map (`/Engine/Maps/Entry`); `OneSdkFacadeDemoPlayerController` starts the purchase subsystem and shows the home screen at startup.

**The purchase flow is in `USamplePurchaseSubsystem` (a GameInstance subsystem), not in the screens.** It is written so that it can be moved into a game as it is.

- At app start: `Configure` → `Connect` → product query + handling of unfinished purchases. Purchases completed outside the app (`OnPurchasesUpdated`) are received even while the store screen is closed.
- A purchase is handled as **grant → finalize**. The token of a granted purchase is written to the save data, so the reward is not given twice when finalizing fails and the same purchase arrives again.
- Only one finalize request is sent for the same purchase (even when a purchase result, a restore and an out-of-app purchase overlap).
- The reward (gold) is `GoldReward` of the product table × quantity. It does not depend on the store price or the product query result.
- A failure is turned into a user message per status (`EOneSdkPurchaseStatus`) and shown in a popup, together with the error code (for example `ONESTORE-12`).
- ONE store's `StoreActionRequired` (10, 11, 1010) is resolved with `UOneStoreExtensions::ResolveStoreAction`, and the request is sent again.
- An App Store promoted purchase (a product picked on the app's App Store page) is received with `UAppStoreExtensions::SetPromotedPurchaseHandler` and continues straight into a purchase.

**Home (`HomeScreenWidget`)**
- Shows the BOM version, the stores included in the build, and the store ONEsdk is using now.
- **Purchase test button**: only **the one button for the store ONEsdk uses in this run** is shown — 「원스토어 결제 테스트」 (ONE store), 「구글 결제 테스트」 (Google Play) or 「애플 결제 테스트」 (App Store). 「홈으로」 or the Android back key returns. The store is decided by the build — the Flavor (OneStore, GooglePlay) on Android, the App Store on iOS (`AppStoreTestScreen`). When no store is available (editor, Windows run), a notice is shown instead of the button.
- **Blueprint 데모 열기** (open the Blueprint demo): goes to a screen where the same purchase flow is built with ONEsdk Blueprint nodes ("Blueprint demo" below).

**Store purchase test (`OneStoreTestScreen`, `GooglePlayTestScreen`, `AppStoreTestScreen`; common base `StoreTestScreenBase`)**

| Section | Content |
|---|---|
| Common purchase · `OneSdk.purchase` | Service Connect, restore purchases (Query Purchases), subscription management screen, manage the last subscription, copy receipt (`OriginalJson` and `Signature` for server validation), Disconnect, detailed SDK log. Pressing a product cell buys it. A cell shows the price / billing period, free trial, first payment price, reward, and an owned or subscribed mark |
| Purchase options · `FOneSdkPurchaseParams` | Quantity, subscription change (replace another owned subscription with the new one) and the replacement mode. ONE store: product name override, promotion. Google Play: personalized price notice. The Google Play base plan, offer and purchase option IDs sent are the ones written in the product table. App Store: Ask to Buy test (sandbox — the purchase comes back waiting for approval). The account token (UUID) is always sent |
| ONE store extensions · `UOneStoreExtensions` | App license (ALC screen), sign-in, update/install, store code, install store, payload of the last purchase, monthly plan (AUTO) cancellation reservation / undo |
| Google Play extensions · `UPlayStoreExtensions` | Account IDs of the last purchase (`accountId`, `profileId`) |
| App Store extensions · `UAppStoreExtensions` | Restore purchases (AppStore.sync), refund request (last purchase), account token of the last purchase, whether payments can be made, storefront (country), offer code entry, Family Sharing, promoted purchase support, subscription expiration and renewal time |

**Blueprint demo (`BlueprintDemoScreen` + `Content/Blueprints/BP_PurchaseExample`)**

The purchase flow is in a Blueprint graph. The screen frame is built in C++ like the other screens, and the buttons only call the events of the graph. Results appear in the log with `[Blueprint]`.

| Event in the graph | Flow |
|---|---|
| `ConnectStore` | Connect → log the result |
| `QueryProducts` | Query Product Details → Show Products (log + product buttons on the screen) |
| `PurchaseProduct` | Purchase → if purchased and not finalized yet, Grant Reward → Consume for a consumable, Acknowledge otherwise → log the result |
| `QueryOwnedPurchases` | Query Purchases → log the result |

- Opening the screen queries the products and makes the product buttons. Pressing a product button runs `PurchaseProduct`.
- The helpers the graph calls (log, grant, consumable check) are in the parent class `UPurchaseExampleBase`. Granting uses `USamplePurchaseSubsystem::GrantOnce`, the same as the C++ flow.

- When the screen's store is not in the build, or ONEsdk uses another store adapter (an All build uses ONE store), the screen only shows a notice and the buttons are disabled. **Test Google Play purchase with a `PackageAndroid.bat GooglePlay` build, and App Store purchase with an iOS build.**
- The subsystem collects the log, so every screen shows the same record. Copy and share in the log panel export it.
- The product list is the DataTable `Content/IAP/DT_Products` (row struct `FSampleProductRow`). It holds the product ID, per-store IDs (only when they differ), the type (INAPP/SUBS/AUTO), whether it is consumable, the reward (`GoldReward`), and the Google Play base plan, offer and purchase option IDs. Finalizing picks Consume or Acknowledge from the consumable column of this table.

## Project structure

```
OneSdkFacadeDemo/
├── OneSdkFacadeDemo.uproject
├── PackageAndroid.bat               ← Android packaging per Flavor
├── CleanAndroidBuildCache.bat       ← run after changing the Flavor
├── CleanProject.bat
├── PackageIOS.sh                    ← iOS packaging (Mac)
├── CleanIOSBuildCache.sh · CleanProject.sh ← cleanup scripts for Mac
├── Build/BatchFiles/Mac/UpdateVersionAfterBuild.sh ← iOS build number (goes up by one with every packaging)
├── Build/IOS/Icons/                 ← iOS app icon source
├── Config/DefaultEngine.ini         ← ONEsdk settings, empty map, game mode
├── Config/DefaultGame.ini           ← folders that are always cooked, Google Play public key (optional)
├── Content/UI/                      ← textures (the screens load them by path)
├── Content/IAP/DT_Products          ← product table (DataTable)
├── Content/Blueprints/BP_PurchaseExample ← graph of the Blueprint demo (purchase flow)
├── Source/OneSdkFacadeDemo/
│   ├── SamplePurchaseSubsystem.*    ← purchase flow (connect, products, purchase, grant, finalize, restore) — the part to move into a game
│   ├── SampleProductRow.h           ← row struct of the product table
│   ├── IAPSaveGame.*                ← saves gold and granted purchase tokens
│   ├── SampleScreenBase.*           ← screen frame built in code (top bar, sections, buttons, log, popups, navigation)
│   ├── HomeScreenWidget.*           ← home
│   ├── StoreTestScreenBase.*        ← common part of the purchase test screens (buttons, product cells, purchase options)
│   ├── OneStoreTestScreen.*         ← ONE store options and extensions
│   ├── GooglePlayTestScreen.*       ← Google Play options and extensions
│   ├── AppStoreTestScreen.*         ← App Store options and extensions (iOS)
│   ├── LicenseTestScreen.*          ← ONE store license (ALC)
│   ├── BlueprintDemoScreen.*        ← Blueprint demo screen (buttons that call the graph's events, product buttons)
│   ├── PurchaseExampleBase.*        ← parent class of the Blueprint graph (events, helpers)
│   └── OneSdkFacadeDemoGameMode.* · OneSdkFacadeDemoPlayerController.*
└── Plugins/OneSdk/                  ← the plugin (see its README for details)
```

## What changed from the original sample

This sample is based on the sample of the `ONEstoreIAP` and `ONEstoreALC` plugins (`ONEstoreIapSample`), which call the ONE store SDK directly.

- The `ONEstoreIAP` and `ONEstoreALC` plugins (direct ONE store SDK calls) → one plugin, `OneSdk` (calls the ONEsdk binaries). The license check is a ONE store extension (`UOneStoreExtensions::QueryLicense`).
- Results branch on a neutral status (`EOneSdkPurchaseStatus`) instead of ONE store response codes; the original code stays in `StoreCode` and `ErrorCode`.
- The public key is in the project settings, not in widget code.
- ONEsdk hides disconnects and reconnects (the original had to reconnect in `OnServiceDisconnected`).

## References

- Developer guide (ONE store, Google Play, App Store): [ONEsdk Unreal plugin guide](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/unified) ([한국어](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/unified))
- Plugin details: [Plugins/OneSdk/README.md](Plugins/OneSdk/README.md) ([한국어](Plugins/OneSdk/README_ko.md))
- ONE store in-app purchase SDK v21: https://onestore-dev.gitbook.io/dev/tools/billing/v21/sdk
- ONE store ALC v2: https://onestore-dev.gitbook.io/dev/tools/alc/alc-application-license-checker-v2
- Google Play Billing Library: https://developer.android.com/google/play/billing/integrate
- Apple StoreKit: https://developer.apple.com/documentation/storekit

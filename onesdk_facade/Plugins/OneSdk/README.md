# ONEsdk (Unreal)

English | [한국어](README_ko.md)

A plugin for using the native ONEsdk binaries (Android and iOS) in Unreal. It exposes ONEsdk purchase (`OneSdk.purchase`) and the store extensions through per-feature classes (`UOneSdkPurchase`, `UOneStoreExtensions`, `UPlayStoreExtensions`, `UAppStoreExtensions`).
The engine wrapper only carries the native ONEsdk results over to the engine.

> The integration steps and the API are described in the [ONEsdk Unreal plugin guide](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/unified) ([Korean](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/unified)). This README covers what is in this folder: the binaries, how the plugin is built, and the file structure.

> Do not use this plugin together with the OnlineSubsystemONEstore plugin in one project. Both write the same Android project settings and handle the same ONE store purchases, and they do not compile together. When both are enabled, the build stops and says why.

- Purchases use a single `UOneSdkPurchase` API for ONE store, Google Play and the App Store, including the subscription management screen (`LaunchManageSubscription`). ONEsdk handles connecting, reconnecting, queuing, one-time callbacks, duplicate purchase prevention, input validation and failure logging.
- Features only ONE store has (sign-in, install/update, monthly plans, store codes, **license**) are exposed through `UOneStoreExtensions` (Java `storeExtensions(OneStoreExtensions.class)`).
- Features only Google Play has (account ID of a purchase) are exposed through `UPlayStoreExtensions` (Java `storeExtensions(GooglePlayExtensions.class)`).
- Features only the App Store has (restoring purchases, refund requests, account tokens, the storefront, offer codes, promoted purchases) are exposed through `UAppStoreExtensions` (Swift `storeExtensions(AppStoreExtensions.self)`).
- On Android a single **Flavor** setting decides which store adapters go into the APK. The store of an iOS build is always the App Store. The same game code compiles unchanged for every Flavor and for iOS.

## Guide

| Looking for | Guide page |
|---|---|
| Adding the plugin to a project and running it for the first time | [Installation](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/unified/getting-started/installation) · [Quickstart](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/unified/getting-started/quickstart) |
| Registering the app and products with the stores | [Store setup](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/unified/store-setup) |
| Project settings (Flavor, license key, BOM version, Maven repository and its credentials) | [ONEsdk settings](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/unified/editor/settings) |
| Per-store profiles, Apply Store, Release Check, Build buttons | [Android Store Profiles and applying a store](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/unified/editor/store-profiles) · [iOS Store Profile](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/unified/editor/ios-store-profile) · [Release checks and packaging](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/unified/editor/build) |
| Command line and CI (the `OneSdkApplyStore` commandlet, `ONESDK_FLAVOR`) | [Command-line and CI builds](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/unified/editor/command-line) |
| Querying products, purchasing, confirming, subscriptions (C++) | [Querying products](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/unified/purchase/query-products) · [Requesting and handling a purchase](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/unified/purchase/buy-and-confirm) · [Clearing unconfirmed purchases and restoring purchases](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/unified/purchase/pending-purchases) · [Selling and changing subscriptions](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/unified/purchase/subscriptions) |
| Blueprint | [Blueprint nodes](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/unified/purchase/blueprint) |
| Verifying purchases on a server | [Server-side purchase verification](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/unified/purchase/server-verification) |
| ONE store extensions (sign-in and update screens, license) | [Handling ONE store sign-in and update screens](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/unified/store-features/store-actions) · [License check](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/unified/store-features/license-check) |
| Google Play and the App Store | [Google Play builds](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/unified/store-features/google-play) · [Apple App Store](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/unified/store-features/app-store) |
| Testing and release | [Device testing](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/unified/test-and-release/testing) · [Release checklist](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/unified/test-and-release/release-checklist) |
| Troubleshooting | [Common problems](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/unified/troubleshooting/troubleshooting) · [Logs](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/unified/troubleshooting/logs) |
| Classes, functions and settings at a glance; mapping to the native ONEsdk | [C++ and Blueprint API at a glance](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/unified/reference) |

## Supported platforms

| Platform | Stores | Native ONEsdk | Build |
|---|---|---|---|
| Android | ONE store, Google Play (chosen by Flavor) | ONEsdk Android — downloaded from a Maven repository. The version is the BOM `OneSdkVersion` (`1.0.0` in the sample) | Build buttons in the Windows editor, the sample's `PackageAndroid.bat` |
| iOS | App Store | ONEsdk iOS `1.0.1` — bundled with the plugin. Minimum iOS 15.0 | Build buttons in the Mac editor, the sample's `PackageIOS.sh`. Xcode 27 or later, UE 5.8.4 or later |
| Others (editor and PC runs) | None | None | Compiles; every request ends with `ModuleNotInstalled` |

Supported Unreal Engine versions: 5.5 or later for Android builds, 5.8.4 or later for iOS builds.

## ONEsdk binaries

### Android

They are downloaded from a Maven repository. If `OneSdkMavenUrl` is empty, Maven Central is used; otherwise that repository. The BOM sets the versions.

| Module | When |
|---|---|
| `com.onestorecorp.onesdk:onesdk-bom:<OneSdkVersion>` (platform) | Always |
| `com.onestorecorp.onesdk:onesdk` | Always |
| `com.onestorecorp.onesdk:onesdk-purchase-onestore` | Flavor `OneStore`, `All` |
| `com.onestorecorp.onesdk:onesdk-purchase-googleplay` | Flavor `GooglePlay`, `All` |

The ONE store SDK that the ONE store adapter depends on (sdk-iap and others) also comes from Maven Central, so no extra repository is needed. For a separate repository, the [ONEsdk settings](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/unified/editor/settings) page of the guide says where to put its URL and credentials.

### iOS

They are in the plugin's `Source/ThirdParty/OneSdkIOS`, so there is nothing to download. The current version is ONEsdk iOS `1.0.1` (`BUILD_INFO.json` has the tag, commit and checksums). `LICENSE.txt` and `NOTICE.txt` in the same folder are the license notices of ONEsdk iOS. ONEsdk iOS is subject to the [One store SDK Service Terms of Use](https://m.onestore.co.kr/common/license/ONESTORE_SDK_TERMS.html); the license of the plugin source does not apply to it.

| Framework | Contents |
|---|---|
| `OneSDKCore` | Core |
| `OneSDKPurchaseAPI` | Purchase API |
| `OneSDK` | Entry point (`OneSdk`) |
| `OneSDKPurchase` | App Store purchase implementation (StoreKit 2) |

- They are dynamic Swift xcframeworks. In an iOS build `OneSdk.Build.cs` links the four into the executable and puts them into the app. The Android store modules and `Flavor` are not used in iOS builds.
- To switch to a new version, run `Source/ThirdParty/OneSdkIOS/UpdateFrameworks.sh <ONEsdk iOS package folder>`. It checks the checksums, then replaces the frameworks, `BUILD_INFO.json` and the notices (`LICENSE.txt`, `NOTICE.txt`).

## Implementation

### How Flavor reaches the build

1. `OneSdk.Build.cs` reads Flavor (the `ONESDK_FLAVOR` environment variable, then the `Flavor` project setting).
2. `OneSdk_UPL.xml` (repositories, BOM, `onesdk`, Java bridge) is always registered; `OneSdk_OneStore_UPL.xml` (`onesdk-purchase-onestore`) and `OneSdk_GooglePlay_UPL.xml` (`onesdk-purchase-googleplay`) are registered only when included in the Flavor.
3. C++ gets `ONESDK_WITH_ONESTORE`, `ONESDK_WITH_GOOGLEPLAY` and `ONESDK_WITH_APPSTORE` (0/1).
4. The ONE store contract types (`purchase.api.onestore`) are always in `onesdk`, so the Java bridge compiles the same for every Flavor. In a run without the ONE store adapter, `storeExtensions` is null, so `UOneStoreExtensions::IsAvailable()` is false.

In an iOS build, whatever the Flavor, no Android UPL is registered and the ONEsdk iOS frameworks are linked. Only `ONESDK_WITH_APPSTORE` is 1, and the build log shows `OneSdk: Flavor=… (ONEstore=False, GooglePlay=False, AppStore=True)`.

An `All` build contains both adapters, but the ONEsdk core uses only one store adapter when the app starts, so purchases go through ONE store. It is not chosen by the plugin code or `Configure`. Test Google Play purchases with a `GooglePlay` build.

### How the native ONEsdk is called

The plugin's C++ API uses the same names as the native ONEsdk (`connect`, `queryProductDetails`, `purchase`, `consume`, `acknowledge`, `queryPurchases`, `launchManageSubscription`). ONEsdk iOS (Swift) has the same method names, argument order and rules as the Android Java API. The name-by-name mapping is in [C++ and Blueprint API at a glance](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/unified/reference) in the guide.

The plugin runs `OneSdk.initialize` (`OneSdk.configure` on iOS) and `OneSdk.purchase.configure` on the first call, using the project settings. Call `UOneSdkPurchase::Configure` to change the keys.

To avoid passing Java objects over JNI, the bridge keeps `ProductDetails` (per product ID) and `PurchaseData` (per purchase token), and passes them back for purchase and confirmation. Anything not kept is found with one query. The iOS bridge (`OneSdkBridgeIOS`) uses the same operation names and result JSON and keeps the objects the same way. It calls ONEsdk iOS on the main thread and returns results on the game thread.

## File structure

```
Plugins/OneSdk/
├── OneSdk.uplugin
├── README.md · README_ko.md
├── Source/OneSdkEditor/                ← Editor only: Android Store Profiles (Status, Apply Store, Release Check, Build Test APK / Build Release AAB), iOS Store Profile (writing the profile, iOS Release Check, Build iOS Test App / Build iOS Release Archive), OneSdkApplyStore commandlet
├── Source/ThirdParty/OneSdkIOS/        ← four ONEsdk iOS xcframeworks (zip), BUILD_INFO.json, LICENSE.txt, NOTICE.txt, UpdateFrameworks.sh
└── Source/OneSdk/
    ├── OneSdk.Build.cs                 ← Flavor -> UPL registration, iOS framework linking, ONESDK_WITH_* definitions
    ├── OneSdk_UPL.xml                  ← Maven repositories, BOM, onesdk, Java bridge (always)
    ├── OneSdk_OneStore_UPL.xml         ← onesdk-purchase-onestore, dev_option
    ├── OneSdk_GooglePlay_UPL.xml       ← onesdk-purchase-googleplay
    ├── Java/
    │   ├── OneSdkBridge.java           ← JNI entry, ONEsdk calls, results -> JSON
    │   ├── PlayOptions.java            ← builds PlayStorePurchaseOptions
    │   └── Json.java
    ├── Public/                         ← UOneSdkPurchase, UOneStoreExtensions, UPlayStoreExtensions, UAppStoreExtensions, types, async nodes, settings
    └── Private/                        ← JNI bridge, JSON conversion, implementation
        └── IOS/OneSdkBridgeIOS.*       ← iOS bridge: calls ONEsdk iOS (ObjC interface), results -> JSON
```

## Known limitations

- ONE store ALC can block the main thread for up to 10 seconds while checking. Call the license check before the first screen, during loading.
- `AUTO` (ONE store monthly plan) works only on ONE store.
- The App Store does not use `OldPurchase` and `ReplacementMode` of a subscription change. How the subscription changes is decided by the subscription group in App Store Connect.
- iOS packaging works only on a Mac. In the Windows editor only editing the iOS Store Profile and Release Check are available.
- On platforms other than Android and iOS, every request ends with `ModuleNotInstalled`.

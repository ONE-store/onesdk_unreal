# OnlineSubsystemONEstore

English | [한국어](README_ko.md)

A plugin that exposes ONE store in-app purchases (IAP SDK v21) and the optional App License Check (ALC) through the standard Unreal Engine **Online Subsystem v1** interfaces. Game code uses only the engine's built-in In-App Purchase Blueprint nodes and `IOnlinePurchase` / `IOnlineStoreV2` / `IOnlineIdentity` / `IOnlineEntitlements`; no ONE store specific code is needed.

| Standard interface | ONE store behavior |
|---|---|
| `IOnlineStoreV2::QueryOffersById` (BP *Read In App Purchase Information2*) | Product details → `FOnlineStoreOffer` (`DynamicFields["ProductType"]` = `inapp` / `subscription`) |
| `IOnlinePurchase::Checkout` (*Start an In-App Purchase*) | Opens the payment UI and converts the result to `FPurchaseReceipt` |
| `IOnlinePurchase::FinalizePurchase(User, TransactionId, ValidationInfo)` (*Finalize In-App Purchase Transaction*) | Managed product → consume, subscription → acknowledge (decided by the receipt's `productType`). The result is reported through `IONEstoreCommerceExtensions::OnFinalizeComplete` (C++) |
| `IOnlinePurchase::QueryReceipts` / `GetReceipts` (*Query for Owned In-App Products*) | Unconsumed managed products + active subscriptions. Queried again automatically when the app resumes; newly completed purchases go to `OnUnexpectedPurchaseReceipt` |
| `IOnlineIdentity::Login` / `IOnlineExternalUI::ShowLoginUI` | ONE store login flow |
| `IOnlineExternalUI::ShowStoreUI` | Subscription management screen (`FShowStoreParams::ProductId` selects one subscription) |
| `IOnlineEntitlements` / `IOnlineIdentity::GetUserPrivilege(CanPlay)` | App license (ALC); see [License check](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem/onestore/license-check) in the guide |

OSS v2 (`UE::Online::ICommerce`) is wrapped automatically by the engine's `OnlineServicesOSSAdapter`. Target engine: **Unreal Engine 5.8**.

> The integration steps and the API are described in the [OnlineSubsystemONEstore guide](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem) ([Korean](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem)). This README covers what is in this folder (modules, SDK dependencies) and the notes you must know.

> Do not use this plugin together with the ONEsdk plugin (OneSdk) in one project. Both write the same Android project settings and handle the same ONE store purchases, and they do not compile together. When both are enabled, the build stops and says why.

## Guide

| Looking for | Guide page |
|---|---|
| Adding the plugin to a project and running it for the first time | [Installation](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem/getting-started/installation) · [Quickstart](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem/getting-started/quickstart) |
| Registering the app and products in Developer Center | [Store setup](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem/store-setup) |
| Project settings (license key, server-side consume/acknowledge, ALC, Test Store, SDK versions) and behavior that is not configurable | [Plugin settings](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem/editor/settings) |
| Per-store profiles, Apply Store, Release Check, Build buttons | [Store Profiles and applying a store](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem/editor/store-profiles) · [Release checks and packaging](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem/editor/build) |
| Command line and CI (parameters and behavior of the `PackageForStore` script, the `ONEstoreApplyStore` commandlet) | [Command-line and CI builds](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem/editor/command-line) |
| Querying products, purchasing, finalizing, subscriptions | [Blueprint purchase flow](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem/purchase/blueprint) · [Querying products](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem/purchase/query-products) · [Requesting and handling a purchase](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem/purchase/buy-and-confirm) · [Clearing unconfirmed purchases and restoring purchases](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem/purchase/pending-purchases) · [Selling and changing subscriptions](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem/purchase/subscriptions) |
| Receipt format and server validation | [Server-side purchase verification](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem/purchase/server-verification) |
| App License Check (ALC) | [License check](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem/onestore/license-check) |
| ONE store specific features (`IONEstoreCommerceExtensions`) and situations to handle in operation | [IONEstoreCommerceExtensions](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem/onestore/extensions) · [Situations to handle in production](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem/onestore/operations) |
| Migrating a Google Play game, building for both stores | [Migrating from Google Play](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem/migration/migration-google-play) · [Building for both stores](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem/migration/dual-store-build) |
| Testing and release | [Device testing](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem/test-and-release/testing) · [Release checklist](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem/test-and-release/release-checklist) |
| Troubleshooting | [Common problems](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem/troubleshooting/troubleshooting) · [Logs](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem/troubleshooting/logs) |
| Interfaces, nodes, types, receipt format, response codes, settings and console commands | [C++ and Blueprint API at a glance](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem/reference) |

One value the guide does not list: the Test Store dropdown offers only None (Korea production) and Global (`onestore_01`); `onestore_02` (United States) can be set only in the ini, in `DevOption`.

## Modules

| Module | Platform | Contents |
|---|---|---|
| `ONEstoreOnlineCommon` | All | Project Settings (`UONEstoreRuntimeSettings`), extension API (`IONEstoreCommerceExtensions`), BP function library and async nodes |
| `OnlineSubsystemONEstore` | Android | Subsystem and interface implementations, Java helpers, UPL (SDK dependencies, manifest) |
| `ONEstoreOnlineEditor` | Editor | Store Profiles panel in Project Settings, Apply Store, Release Check, Build buttons, `ONEstoreApplyStore` commandlet |

Gradle downloads the ONE store SDK from Maven Central when packaging. The defaults of the `SdkIapVersion` / `SdkLicensingVersion` project settings are `com.onestorecorp.sdk:sdk-iap` `21.04.00` and `sdk-licensing` `2.2.1`; `sdk-licensing` is added only to builds with ALC enabled.

The command-line build script is `Scripts/PackageForStore.ps1` (wrapped by `PackageForStore.bat`), and the per-store `AndroidEngine.ini` templates are in `Scripts/Templates/`.

## Notes

- Managed products must be consumed and subscriptions acknowledged **within 3 days** (otherwise they are refunded automatically). Always run `QueryReceipts` → grant pending items → Finalize at app start. Later changes are reported by the automatic re-query on resume and `OnUnexpectedPurchaseReceipt`.
- Do not enable GooglePlay IAP at the same time: `bEnableGooglePlaySupport=False`, `[OnlineSubsystemGooglePlay.Store] bSupportsInAppPurchasing=false`. *Apply Store* and `PackageForStore.ps1` write these values per store. To ship to both stores, build after *Apply Store* for each store, or use *Build Test APK* / *Build Release AAB* or the script.
- `RESULT_SECURITY_ERROR(12)` ("payment requested from an abnormal app") during connection means ONE store's verification failed. Register the device account as an IAP test ID (Sandbox), or use a build signed with the same key as the APK in Developer Center. After fixing it, the next operation reconnects automatically without restarting the app.
- The editor and Windows have no ONE store subsystem. Unless the project sets another platform service, the engine's NULL subsystem answers instead: fake offers, purchases that never complete, no ONE store extensions. That is enough to look at screens and call flow; test real purchase flows on an Android device.

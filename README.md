# ONEsdk for Unreal Engine

English | [한국어](README_ko.md)

Unreal Engine 5 plugins for ONE store in-app purchase. Each plugin comes with a sample project.

| Folder | Plugin | What it does |
|---|---|---|
| [`onesdk_facade`](onesdk_facade/README.md) | **ONEsdk** (`Plugins/OneSdk`) | Store-neutral in-app purchase through the native ONEsdk: ONE store and Google Play on Android, the App Store on iOS. Store extensions such as the ONE store license check (ALC). C++ and Blueprint |
| [`onlinesubsystem`](onlinesubsystem/README.md) | **OnlineSubsystemONEstore** (`Plugins/OnlineSubsystemONEstore`) | ONE store in-app purchase and ALC through the standard Unreal Online Subsystem interfaces (`IOnlineStoreV2`, `IOnlinePurchase`, `IOnlineIdentity`, `IOnlineExternalUI`). Android |

## Which plugin to use

- **ONEsdk** — one purchase code path for several stores (ONE store, Google Play, the App Store).
- **OnlineSubsystemONEstore** — the game already sells in-app items through the engine's Online Subsystem (for example with `OnlineSubsystemGooglePlay`) and adds ONE store without changing game code.

## Requirements

| Plugin | Unreal Engine | Platforms |
|---|---|---|
| ONEsdk | 5.5 or later for Android builds, 5.8.4 or later for iOS builds (Xcode 27 or later) | Android, iOS |
| OnlineSubsystemONEstore | 5.8 | Android |

## Getting started

**ONEsdk**

1. Copy `onesdk_facade/Plugins/OneSdk/` into the `Plugins/` folder of your game project.
2. Follow the [ONEsdk guide](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/unified).

**OnlineSubsystemONEstore**

1. Copy `onlinesubsystem/Plugins/OnlineSubsystemONEstore/` into the `Plugins/` folder of your game project.
2. Follow the [OnlineSubsystemONEstore guide](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem), or [Migrating from Google Play](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem/migration/migration-google-play) for a game that already uses Google Play billing.

## Documents

| Document | English | Korean |
|---|---|---|
| ONEsdk plugin | [README](onesdk_facade/Plugins/OneSdk/README.md) | [README_ko](onesdk_facade/Plugins/OneSdk/README_ko.md) |
| ONEsdk guide | [Guide](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/unified) | [가이드](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/unified) |
| ONEsdk sample (OneSdkFacadeDemo) | [README](onesdk_facade/README.md) | [README_ko](onesdk_facade/README_ko.md) |
| OnlineSubsystemONEstore plugin | [README](onlinesubsystem/Plugins/OnlineSubsystemONEstore/README.md) | [README_ko](onlinesubsystem/Plugins/OnlineSubsystemONEstore/README_ko.md) |
| OnlineSubsystemONEstore guide | [Guide](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem) | [가이드](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem) |
| Google Play → ONE store migration | [Migrating from Google Play](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem/migration/migration-google-play) | [Google Play 에서 전환](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem/migration/migration-google-play) |
| OnlineSubsystemONEstore sample (OneStoreIapOssDemo) | [README](onlinesubsystem/README.md) | [README_ko](onlinesubsystem/README_ko.md) |

ONE store developer documentation: https://onestore-dev.gitbook.io/dev

## Support

For questions about integrating the plugins, email the ONE store Developer Center at [devhelper@onestore.net](mailto:devhelper@onestore.net). Issues are turned off in this repository.

## License

The plugin source code and the sample projects in this repository are licensed under the Apache License, Version 2.0 (see `LICENSE.txt`).

```text
Copyright 2026 One store Co., Ltd.

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

    http://www.apache.org/licenses/LICENSE-2.0

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
limitations under the License.
```

The ONE store SDKs that the plugins use are not part of this license. These are ONEsdk for iOS, whose XCFrameworks are bundled in `onesdk_facade/Plugins/OneSdk/Source/ThirdParty/OneSdkIOS` (see `LICENSE.txt` and `NOTICE.txt` in that folder), and the ONE store SDKs for Android, which the build downloads from a Maven repository. They are subject to the [One store SDK Service Terms of Use](https://m.onestore.co.kr/common/license/ONESTORE_SDK_TERMS.html), which, among other things, prohibit reverse engineering, decompiling, or modifying the SDK. The ONEstore name, logo, and icons are trademarks of One store Co., Ltd. and are not licensed under the Apache License.

The files that carry an Epic Games copyright notice (four files in `onesdk_facade/Source`) were generated from an Unreal Engine project template. The Apache License does not apply to them; the Unreal Engine EULA does.

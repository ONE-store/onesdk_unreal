# ONEsdk for Unreal Engine

[English](README.md) | 한국어

원스토어 인앱결제를 위한 언리얼 엔진 5 플러그인입니다. 플러그인마다 샘플 프로젝트가 함께 있습니다.

| 폴더 | 플러그인 | 하는 일 |
|---|---|---|
| [`onesdk_facade`](onesdk_facade/README_ko.md) | **ONEsdk** (`Plugins/OneSdk`) | 네이티브 ONEsdk 를 통한 스토어 중립 인앱결제: Android 는 원스토어 · 구글플레이, iOS 는 App Store. 원스토어 라이선스 확인(ALC) 같은 스토어 확장. C++ · Blueprint |
| [`onlinesubsystem`](onlinesubsystem/README_ko.md) | **OnlineSubsystemONEstore** (`Plugins/OnlineSubsystemONEstore`) | 언리얼 Online Subsystem 표준 인터페이스(`IOnlineStoreV2` · `IOnlinePurchase` · `IOnlineIdentity` · `IOnlineExternalUI`)로 쓰는 원스토어 인앱결제와 ALC. Android |

## 어느 플러그인을 쓸까

- **ONEsdk** — 여러 스토어(원스토어 · 구글플레이 · App Store)를 결제 코드 하나로 다룰 때.
- **OnlineSubsystemONEstore** — 게임이 이미 엔진의 Online Subsystem(예: `OnlineSubsystemGooglePlay`)으로 인앱 상품을 팔고 있고, 게임 코드를 바꾸지 않고 원스토어를 추가할 때.

## 요구 사항

| 플러그인 | Unreal Engine | 플랫폼 |
|---|---|---|
| ONEsdk | Android 빌드는 5.5 이상, iOS 빌드는 5.8.4 이상(Xcode 27 이상) | Android, iOS |
| OnlineSubsystemONEstore | 5.8 | Android |

## 시작하기

**ONEsdk**

1. `onesdk_facade/Plugins/OneSdk/` 를 게임 프로젝트의 `Plugins/` 폴더에 복사합니다.
2. [ONEsdk 가이드](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/unified)를 따릅니다.

**OnlineSubsystemONEstore**

1. `onlinesubsystem/Plugins/OnlineSubsystemONEstore/` 를 게임 프로젝트의 `Plugins/` 폴더에 복사합니다.
2. [OnlineSubsystemONEstore 가이드](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem)를 따릅니다. 이미 구글플레이 결제를 쓰는 게임은 [Google Play 에서 전환](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem/migration/migration-google-play)을 봅니다.

## 문서

| 문서 | 영문 | 한글 |
|---|---|---|
| ONEsdk 플러그인 | [README](onesdk_facade/Plugins/OneSdk/README.md) | [README_ko](onesdk_facade/Plugins/OneSdk/README_ko.md) |
| ONEsdk 가이드 | [Guide](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/unified) | [가이드](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/unified) |
| ONEsdk 샘플 (OneSdkFacadeDemo) | [README](onesdk_facade/README.md) | [README_ko](onesdk_facade/README_ko.md) |
| OnlineSubsystemONEstore 플러그인 | [README](onlinesubsystem/Plugins/OnlineSubsystemONEstore/README.md) | [README_ko](onlinesubsystem/Plugins/OnlineSubsystemONEstore/README_ko.md) |
| OnlineSubsystemONEstore 가이드 | [Guide](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem) | [가이드](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem) |
| Google Play → ONE store 전환 | [Migrating from Google Play](https://onestore-dev.gitbook.io/dev/eng/tools/onesdk/unreal/online-subsystem/migration/migration-google-play) | [Google Play 에서 전환](https://onestore-dev.gitbook.io/dev/tools/onesdk/unreal/online-subsystem/migration/migration-google-play) |
| OnlineSubsystemONEstore 샘플 (OneStoreIapOssDemo) | [README](onlinesubsystem/README.md) | [README_ko](onlinesubsystem/README_ko.md) |

원스토어 개발자 문서: https://onestore-dev.gitbook.io/dev

## 문의

플러그인 탑재에 대한 문의는 원스토어 개발자센터 메일 [devhelper@onestore.net](mailto:devhelper@onestore.net) 로 보내 주세요. 이 저장소는 이슈(Issues)를 받지 않습니다.

## 라이선스

이 저장소의 플러그인 소스 코드와 샘플 프로젝트에는 Apache License 2.0 이 적용됩니다(`LICENSE.txt`).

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

플러그인이 사용하는 원스토어 SDK 는 이 라이선스의 대상이 아닙니다. `onesdk_facade/Plugins/OneSdk/Source/ThirdParty/OneSdkIOS` 에 들어 있는 ONEsdk iOS XCFramework(같은 폴더의 `LICENSE.txt` · `NOTICE.txt` 참고)와, 빌드할 때 Maven 저장소에서 받는 Android 용 원스토어 SDK 가 여기에 해당합니다. 이 SDK 에는 [원스토어 SDK서비스 이용약관](https://m.onestore.co.kr/common/license/ONESTORE_SDK_TERMS.html)이 적용되며, 약관은 SDK 의 역분석 · 디컴파일 · 수정 등을 금지합니다. ONEstore 의 이름 · 로고 · 아이콘은 One store Co., Ltd. 의 상표이며 Apache License 2.0 의 대상이 아닙니다.

Epic Games 의 저작권 표기가 있는 파일(`onesdk_facade/Source` 의 4개)은 Unreal Engine 프로젝트 템플릿이 만든 파일입니다. 이 파일에는 Apache License 2.0 이 아니라 Unreal Engine EULA 가 적용됩니다.

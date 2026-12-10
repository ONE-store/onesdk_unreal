// Copyright One store Co., Ltd.

#include "OneSdkSettingsCustomization.h"
#include "DetailCategoryBuilder.h"
#include "DetailLayoutBuilder.h"
#include "DetailWidgetRow.h"
#include "IDetailGroup.h"
#include "IDetailPropertyRow.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Notifications/NotificationManager.h"
#include "HAL/PlatformProcess.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OneSdkIosApplier.h"
#include "OneSdkPluginConflict.h"
#include "OneSdkStoreApplier.h"
#include "OneSdkStoreChecker.h"
#include "OneSdkStorePackager.h"
#include "Styling/AppStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SComboBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Notifications/SNotificationList.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

DEFINE_LOG_CATEGORY_STATIC(LogOneSdkEditor, Log, All);

#define LOCTEXT_NAMESPACE "OneSdkSettingsCustomization"

namespace
{
	FText StoreLabel(EOneSdkFlavor Flavor)
	{
		switch (Flavor)
		{
		case EOneSdkFlavor::OneStore:	return LOCTEXT("StoreOneStore", "ONE store");
		case EOneSdkFlavor::GooglePlay:	return LOCTEXT("StoreGooglePlay", "Google Play");
		default:						return LOCTEXT("StoreAll", "Both (test)");
		}
	}

	// "Applied: ONE store" or "... differs from its profile: ..." - drawn every frame, so keep it cheap (string compares only)
	FText StatusText()
	{
		const EOneSdkFlavor Flavor = GetDefault<UOneSdkSettings>()->Flavor;
		const TArray<FString> Mismatches = FOneSdkStoreApplier::FindMismatches(Flavor);
		if (Mismatches.IsEmpty())
		{
			return FText::Format(LOCTEXT("StatusApplied", "Applied: {0}"), StoreLabel(Flavor));
		}
		return FText::Format(LOCTEXT("StatusMismatch", "Flavor is {0}, but the project differs from its profile: {1}. Click Apply Store to match."),
			StoreLabel(Flavor), FText::FromString(FString::Join(Mismatches, TEXT(", "))));
	}

	FSlateColor StatusColor()
	{
		return FOneSdkStoreApplier::FindMismatches(GetDefault<UOneSdkSettings>()->Flavor).IsEmpty()
			? FSlateColor::UseForeground()
			: FAppStyle::Get().GetSlateColor(TEXT("Colors.Warning"));
	}

	EOneSdkFlavor CurrentFlavor()
	{
		return GetDefault<UOneSdkSettings>()->Flavor;
	}

	// For button labels: "Both" instead of "Both (test)"
	FText StoreButtonName(EOneSdkFlavor Flavor)
	{
		return Flavor == EOneSdkFlavor::All ? LOCTEXT("StoreBoth", "Both") : StoreLabel(Flavor);
	}

	// Label in the Test Store dropdown. Values set only in the ini, such as onestore_02, are shown as is
	FText TestStoreLabel(const FString& DevOption)
	{
		if (DevOption.IsEmpty())
		{
			return LOCTEXT("TestStoreNone", "None (Korea)");
		}
		if (DevOption == TEXT("onestore_01"))
		{
			return LOCTEXT("TestStoreGlobal", "Global");
		}
		return FText::Format(LOCTEXT("TestStoreOther", "{0} (set in DefaultEngine.ini)"), FText::FromString(DevOption));
	}

	TSharedRef<SWidget> NameText(const FText& Name, const FText& Tooltip)
	{
		return SNew(STextBlock)
			.Font(IDetailLayoutBuilder::GetDetailFont())
			.Text(Name)
			.ToolTipText(Tooltip);
	}

	TSharedRef<SWidget> HelpText(const FText& Text, const FSlateColor& Color = FSlateColor::UseSubduedForeground())
	{
		return SNew(STextBlock)
			.Font(IDetailLayoutBuilder::GetDetailFont())
			.AutoWrapText(true)
			.ColorAndOpacity(Color)
			.Text(Text);
	}
}

TSharedRef<IDetailCustomization> FOneSdkSettingsCustomization::MakeInstance()
{
	return MakeShared<FOneSdkSettingsCustomization>();
}

void FOneSdkSettingsCustomization::CustomizeDetails(IDetailLayoutBuilder& DetailBuilder)
{
	// Apply Store changes Flavor together with the profile. Changing it here alone would leave the package name, icon and signing key out of sync
	DetailBuilder.EditDefaultProperty(DetailBuilder.GetProperty(GET_MEMBER_NAME_CHECKED(UOneSdkSettings, Flavor)))
		->IsEnabled(false)
		.ToolTip(LOCTEXT("FlavorTip", "Store modules included in the build. Change it with Apply Store in Android Store Profiles."));

	IDetailCategoryBuilder& Category = DetailBuilder.EditCategory(TEXT("Android Store Profiles"), LOCTEXT("AndroidCategory", "Android Store Profiles"));

	// The other ONE store plugin in the same project: say so before anything else. Builds are refused (OneSdk.Build.cs)
	if (FOneSdkPluginConflict::IsOtherPluginEnabled())
	{
		Category.AddCustomRow(LOCTEXT("ConflictFilter", "Plugin Conflict OnlineSubsystemONEstore"))
			.NameContent()
			[
				NameText(LOCTEXT("ConflictName", "Plugin Conflict"), LOCTEXT("ConflictTip", "ONEsdk and OnlineSubsystemONEstore cannot be used in the same project"))
			]
			.ValueContent()
			.MinDesiredWidth(360.f)
			[
				HelpText(FOneSdkPluginConflict::Message(), FAppStyle::Get().GetSlateColor(TEXT("Colors.Error")))
			];
	}

	// Add the profiles by hand so that the status row stays on top
	Category.AddCustomRow(LOCTEXT("StatusFilter", "Status"))
		.NameContent()
		[
			NameText(LOCTEXT("StatusName", "Status"), LOCTEXT("StatusTip", "Whether the project settings (Flavor and Android settings) match the store profile"))
		]
		.ValueContent()
		.MinDesiredWidth(360.f)
		[
			SNew(STextBlock)
			.Font(IDetailLayoutBuilder::GetDetailFont())
			.AutoWrapText(true)
			.Text_Static(&StatusText)
			.ColorAndOpacity_Static(&StatusColor)
		];

	// Signing passwords are not shown in the settings (DefaultEngine.ini is committed). Only explain where to put them
	Category.AddCustomRow(LOCTEXT("PasswordFilter", "Signing Password KeyStore"))
		.NameContent()
		[
			NameText(LOCTEXT("PasswordName", "Signing Passwords"), LOCTEXT("PasswordNameTip", "Where to put the keystore and key passwords"))
		]
		.ValueContent()
		.MinDesiredWidth(360.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f)
			[
				HelpText(LOCTEXT("PasswordText", "Keystore passwords are not stored here. Put them in Config/UserEngine.ini (not committed to git).\n"
					"Add KeyStorePassword= and KeyPassword= for each store's keystore under [OneSdkSigning.OneStore] and [OneSdkSigning.GooglePlay], "
					"even when both stores use the same keystore. Apply Store and packaging copy that store's values into the Android settings."),
					FSlateColor::UseForeground())
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()
				[
					SNew(SButton)
					.IsFocusable(false)
					.Text(LOCTEXT("OpenUserEngine", "Open UserEngine.ini"))
					.ToolTipText(LOCTEXT("OpenUserEngineTip", "Opens Config/UserEngine.ini. Adds empty store sections if missing (creates the file if needed)."))
					.OnClicked_Static(&OnOpenUserEngineIni)
				]
			]
		];

	// One group per store: the profile fields plus that store's own settings (ONE store license key, Test Store).
	// The ini keys stay as they are (OneStorePublicKey and OneStoreDevOption are outside the profile)
	auto AddStoreGroup = [&DetailBuilder, &Category](FName ProfileName, const FText& Label) -> IDetailGroup&
	{
		TSharedRef<IPropertyHandle> Profile = DetailBuilder.GetProperty(ProfileName);
		DetailBuilder.HideProperty(Profile);
		// Start expanded - ToggleExpansion does nothing here because the group has no tree node until the layout is built
		IDetailGroup& Group = Category.AddGroup(ProfileName, Label, false, true);
		uint32 NumChildren = 0;
		Profile->GetNumChildren(NumChildren);
		for (uint32 Index = 0; Index < NumChildren; ++Index)
		{
			Group.AddPropertyRow(Profile->GetChildHandle(Index).ToSharedRef());
		}
		return Group;
	};
	IDetailGroup& OneStoreGroup = AddStoreGroup(GET_MEMBER_NAME_CHECKED(UOneSdkSettings, OneStoreProfile), StoreLabel(EOneSdkFlavor::OneStore));
	TSharedRef<IPropertyHandle> PublicKey = DetailBuilder.GetProperty(GET_MEMBER_NAME_CHECKED(UOneSdkSettings, OneStorePublicKey));
	DetailBuilder.HideProperty(PublicKey);
	OneStoreGroup.AddPropertyRow(PublicKey);
	TSharedRef<IPropertyHandle> DevOption = DetailBuilder.GetProperty(GET_MEMBER_NAME_CHECKED(UOneSdkSettings, OneStoreDevOption));
	DetailBuilder.HideProperty(DevOption);
	AddTestStoreRow(OneStoreGroup, DevOption);
	AddStoreGroup(GET_MEMBER_NAME_CHECKED(UOneSdkSettings, GooglePlayProfile), StoreLabel(EOneSdkFlavor::GooglePlay));

	auto MakeButton = [](const FText& Label, const FText& Tooltip, TFunction<FReply()> OnClicked)
	{
		return SNew(SButton)
			.IsFocusable(false)
			.Text(Label)
			.ToolTipText(Tooltip)
			.OnClicked_Lambda(MoveTemp(OnClicked));
	};
	Category.AddCustomRow(LOCTEXT("ApplyFilter", "Apply Store"))
		.NameContent()
		[
			NameText(LOCTEXT("ApplyName", "Apply Store"), LOCTEXT("ApplyNameTip", "Applies Flavor and the store's package name, app name, icon, signing key and version to the project (DefaultEngine.ini, Build/Android/res). Clears the Android build cache when Flavor changes. You can then package from the editor as usual."))
		]
		.ValueContent()
		.MinDesiredWidth(360.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 2.f, 4.f, 2.f)
			[
				MakeButton(StoreLabel(EOneSdkFlavor::OneStore), LOCTEXT("ApplyOneStoreTip", "Flavor = OneStore, apply the ONE store profile"),
					[]() { return OnApply(EOneSdkFlavor::OneStore); })
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 2.f, 4.f, 2.f)
			[
				MakeButton(StoreLabel(EOneSdkFlavor::GooglePlay), LOCTEXT("ApplyGooglePlayTip", "Flavor = GooglePlay, apply the Google Play profile"),
					[]() { return OnApply(EOneSdkFlavor::GooglePlay); })
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 2.f)
			[
				MakeButton(StoreLabel(EOneSdkFlavor::All), LOCTEXT("ApplyAllTip", "Flavor = All, apply the ONE store profile. Test build with both store modules."),
					[]() { return OnApply(EOneSdkFlavor::All); })
			]
		];

	// The buttons below handle only the applied store (Flavor). For another store, use Apply Store first
	auto CurrentButton = [](TFunction<FText(EOneSdkFlavor)> Label, TFunction<FText(EOneSdkFlavor)> Tooltip, bool bStoreOnly, TFunction<void(EOneSdkFlavor)> OnClicked)
	{
		return SNew(SButton)
			.IsFocusable(false)
			.Text_Lambda([Label]() { return Label(CurrentFlavor()); })
			.ToolTipText_Lambda([Tooltip, bStoreOnly]()
			{
				const EOneSdkFlavor Flavor = CurrentFlavor();
				return bStoreOnly && Flavor == EOneSdkFlavor::All
					? LOCTEXT("StoreOnlyTip", "Both (test) is not a store build. Apply ONE store or Google Play first.")
					: Tooltip(Flavor);
			})
			.IsEnabled_Lambda([bStoreOnly]() { return !bStoreOnly || CurrentFlavor() != EOneSdkFlavor::All; })
			.OnClicked_Lambda([OnClicked]() { OnClicked(CurrentFlavor()); return FReply::Handled(); });
	};

	Category.AddCustomRow(LOCTEXT("CheckFilter", "Release Check"))
		.NameContent()
		[
			NameText(LOCTEXT("CheckName", "Release Check"), LOCTEXT("CheckNameTip", "Checks that a store build can be made for the applied store: license key, signing keystore and passwords, icon, version, debug and test settings. Results go to Message Log > ONEsdk."))
		]
		.ValueContent()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 2.f)
			[
				CurrentButton(
					[](EOneSdkFlavor Flavor) { return FText::Format(LOCTEXT("CheckButton", "{0} Release Check"), StoreButtonName(Flavor)); },
					[](EOneSdkFlavor Flavor) { return FText::Format(LOCTEXT("CheckButtonTip", "Release check with the {0} profile"), StoreButtonName(Flavor)); },
					true,
					[](EOneSdkFlavor Flavor) { OnCheck(Flavor); })
			]
		];

	// Packaging: test APK (Development) and store upload AAB (Shipping)
	Category.AddCustomRow(LOCTEXT("TestApkFilter", "Package Build Test APK Development"))
		.NameContent()
		[
			NameText(LOCTEXT("TestApkName", "Build Test APK"), LOCTEXT("TestApkNameTip", "Builds a Development APK of the applied store for device testing (same as PackageAndroid.bat <Store>). Signed with the debug signing settings (DebugKeyStore). Output: Build/Packages/<Flavor>-Development/"))
		]
		.ValueContent()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 2.f)
			[
				CurrentButton(
					[](EOneSdkFlavor Flavor) { return FText::Format(LOCTEXT("TestApkButton", "Build {0} Test APK"), StoreButtonName(Flavor)); },
					[](EOneSdkFlavor Flavor)
					{
						return Flavor == EOneSdkFlavor::All
							? LOCTEXT("TestApkAllTip", "Test APK with both store modules")
							: FText::Format(LOCTEXT("TestApkButtonTip", "{0} test APK"), StoreButtonName(Flavor));
					},
					false,
					[](EOneSdkFlavor Flavor) { FOneSdkStorePackager::Package(Flavor, false); })
			]
		];
	Category.AddCustomRow(LOCTEXT("ReleaseAabFilter", "Package Build Release AAB Shipping"))
		.NameContent()
		[
			NameText(LOCTEXT("ReleaseAabName", "Build Release AAB"), LOCTEXT("ReleaseAabNameTip", "Builds a Shipping AAB for uploading to the applied store (same as PackageAndroid.bat <Store> Shipping). Runs Release Check first and stops on errors, signs with the distribution key (Key Store), and packs game data into the bundle. Output: Build/Packages/<Flavor>-Shipping/"))
		]
		.ValueContent()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 2.f)
			[
				CurrentButton(
					[](EOneSdkFlavor Flavor) { return FText::Format(LOCTEXT("ReleaseAabButton", "Build {0} Release AAB"), StoreButtonName(Flavor)); },
					[](EOneSdkFlavor Flavor) { return FText::Format(LOCTEXT("ReleaseAabButtonTip", "{0} AAB for store upload"), StoreButtonName(Flavor)); },
					true,
					[](EOneSdkFlavor Flavor) { FOneSdkStorePackager::Package(Flavor, true); })
			]
		];

	CustomizeIos(DetailBuilder);
}

void FOneSdkSettingsCustomization::CustomizeIos(IDetailLayoutBuilder& DetailBuilder)
{
	// The display name is given here: the engine would show the category name as "IOS Store Profile"
	IDetailCategoryBuilder& Category = DetailBuilder.EditCategory(TEXT("iOS Store Profile"), LOCTEXT("IosCategory", "iOS Store Profile"));

	// The fields of the profile, without the struct row around them
	TSharedRef<IPropertyHandle> Profile = DetailBuilder.GetProperty(GET_MEMBER_NAME_CHECKED(UOneSdkSettings, AppStoreProfile));
	DetailBuilder.HideProperty(Profile);
	uint32 NumChildren = 0;
	Profile->GetNumChildren(NumChildren);
	for (uint32 Index = 0; Index < NumChildren; ++Index)
	{
		Category.AddProperty(Profile->GetChildHandle(Index));
	}

	// Packaging runs Xcode, so the Build buttons work only on a Mac. The profile can be edited and checked anywhere
	auto MakeButton = [](const FText& Label, const FText& Tooltip, bool bNeedsMac, TFunction<void()> OnClicked)
	{
		const bool bEnabled = !bNeedsMac || FOneSdkStorePackager::CanPackageIos();
		return SNew(SButton)
			.IsFocusable(false)
			.Text(Label)
			.ToolTipText(bEnabled ? Tooltip : LOCTEXT("NeedsMacTip", "iOS packaging needs a Mac. Open the project in the editor on a Mac, or run PackageIOS.sh there."))
			.IsEnabled(bEnabled)
			.OnClicked_Lambda([OnClicked]() { OnClicked(); return FReply::Handled(); });
	};

	Category.AddCustomRow(LOCTEXT("IosCheckFilter", "Release Check"))
		.NameContent()
		[
			NameText(LOCTEXT("IosCheckName", "Release Check"), LOCTEXT("IosCheckNameTip", "Checks that an App Store build can be made: bundle ID, version, app icon, signing and debug settings. Results go to Message Log > ONEsdk."))
		]
		.ValueContent()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 2.f)
			[
				MakeButton(LOCTEXT("IosCheckButton", "iOS Release Check"), LOCTEXT("IosCheckButtonTip", "Release check with the iOS store profile"),
					false, []() { OnCheckIos(); })
			]
		];

	// Packaging: test app (Development) and App Store archive (Shipping)
	Category.AddCustomRow(LOCTEXT("IosTestAppFilter", "Package Build iOS Test App Development"))
		.NameContent()
		[
			NameText(LOCTEXT("IosTestAppName", "Build Test App"), LOCTEXT("IosTestAppNameTip", "Builds a Development app for device testing (same as PackageIOS.sh). Output: Build/Packages/AppStore-Development/"))
		]
		.ValueContent()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 2.f)
			[
				MakeButton(LOCTEXT("IosTestAppButton", "Build iOS Test App"), LOCTEXT("IosTestAppButtonTip", "iOS test app, development signing"),
					true, []() { FOneSdkStorePackager::PackageIos(false); })
			]
		];
	Category.AddCustomRow(LOCTEXT("IosArchiveFilter", "Package Build iOS Release Archive Shipping App Store xcarchive"))
		.NameContent()
		[
			NameText(LOCTEXT("IosArchiveName", "Build Release Archive"), LOCTEXT("IosArchiveNameTip", "Builds the Shipping app and archives it for the App Store (same as PackageIOS.sh Shipping). Runs Release Check first and stops on errors. The .xcarchive goes to Xcode's archive library: validate and upload it from Xcode > Window > Organizer."))
		]
		.ValueContent()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 2.f)
			[
				MakeButton(LOCTEXT("IosArchiveButton", "Build iOS Release Archive"), LOCTEXT("IosArchiveButtonTip", "Xcode archive for App Store upload"),
					true, []() { FOneSdkStorePackager::PackageIos(true); })
			]
		];
}

void FOneSdkSettingsCustomization::AddTestStoreRow(IDetailGroup& Group, TSharedRef<IPropertyHandle> DevOption)
{
	// Only Korea (empty) and Global can be picked. Other values, such as onestore_02 (United States), are set only in the ini
	TestStoreOptions = { MakeShared<FString>(), MakeShared<FString>(TEXT("onestore_01")) };

	auto CurrentValue = [DevOption]()
	{
		FString Value;
		DevOption->GetValue(Value);
		return Value;
	};
	TSharedPtr<FString> Selected = TestStoreOptions[0];
	for (const TSharedPtr<FString>& Option : TestStoreOptions)
	{
		if (*Option == CurrentValue())
		{
			Selected = Option;
		}
	}

	Group.AddWidgetRow()
		.FilterString(LOCTEXT("TestStoreFilter", "Test Store OneStoreDevOption dev_option Global"))
		.NameContent()
		[
			NameText(LOCTEXT("TestStoreName", "Test Store"), LOCTEXT("TestStoreNameTip", "ONE store test environment (onestore:dev_option). OneStoreDevOption in DefaultEngine.ini."))
		]
		.ValueContent()
		.MinDesiredWidth(360.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()
				[
					SNew(SComboBox<TSharedPtr<FString>>)
					.OptionsSource(&TestStoreOptions)
					.InitiallySelectedItem(Selected)
					.OnGenerateWidget_Lambda([](TSharedPtr<FString> Option)
					{
						return SNew(STextBlock).Font(IDetailLayoutBuilder::GetDetailFont()).Text(TestStoreLabel(*Option));
					})
					.OnSelectionChanged_Lambda([DevOption, CurrentValue](TSharedPtr<FString> Option, ESelectInfo::Type)
					{
						if (Option.IsValid() && *Option != CurrentValue())
						{
							DevOption->SetValue(*Option);
						}
					})
					[
						SNew(STextBlock)
						.Font(IDetailLayoutBuilder::GetDetailFont())
						.Text_Lambda([CurrentValue]() { return TestStoreLabel(CurrentValue()); })
					]
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f)
			[
				HelpText(LOCTEXT("TestStoreHelp", "Sets the onestore:dev_option meta-data in AndroidManifest.xml to connect to a ONE store test environment."))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f)
			[
				HelpText(LOCTEXT("TestStoreNote", "Note: For testing only. Always keep None for release builds. Otherwise Release Check fails and Build Release AAB is blocked."),
					FAppStyle::Get().GetSlateColor(TEXT("Colors.Warning")))
			]
		];
}

FReply FOneSdkSettingsCustomization::OnApply(EOneSdkFlavor Flavor)
{
	TArray<FString> Log;
	const bool bOk = FOneSdkStoreApplier::Apply(Flavor, Log);
	if (Log.IsEmpty())
	{
		Log.Add(TEXT("Nothing changed."));
	}

	FNotificationInfo Info(bOk ? LOCTEXT("Applied", "ONEsdk: Store settings applied") : LOCTEXT("ApplyFailed", "ONEsdk: Failed to apply store settings"));
	Info.SubText = FText::FromString(FString::Join(Log, TEXT("\n")));
	Info.ExpireDuration = bOk ? 6.f : 10.f;
	Info.bUseSuccessFailIcons = true;
	if (TSharedPtr<SNotificationItem> Item = FSlateNotificationManager::Get().AddNotification(Info))
	{
		Item->SetCompletionState(bOk ? SNotificationItem::CS_Success : SNotificationItem::CS_Fail);
	}
	return FReply::Handled();
}

void FOneSdkSettingsCustomization::OnIosProfileEdited()
{
	TArray<FString> Log;
	const bool bOk = FOneSdkIosApplier::Apply(Log);
	for (const FString& Line : Log)
	{
		UE_LOG(LogOneSdkEditor, Display, TEXT("iOS store profile: %s"), *Line);
	}
	// Nothing to show when the edit changed nothing in the project (a field left empty, or the same value)
	if ((bOk && Log.IsEmpty()) || !FSlateApplication::IsInitialized())
	{
		return;
	}

	FNotificationInfo Info(bOk ? LOCTEXT("IosApplied", "ONEsdk: iOS project settings updated") : LOCTEXT("IosApplyFailed", "ONEsdk: Failed to update the iOS project settings"));
	Info.SubText = FText::FromString(FString::Join(Log, TEXT("\n")));
	Info.ExpireDuration = bOk ? 4.f : 10.f;
	Info.bUseSuccessFailIcons = true;
	if (TSharedPtr<SNotificationItem> Item = FSlateNotificationManager::Get().AddNotification(Info))
	{
		Item->SetCompletionState(bOk ? SNotificationItem::CS_Success : SNotificationItem::CS_Fail);
	}
}

FReply FOneSdkSettingsCustomization::OnCheckIos()
{
	const TArray<FOneSdkCheckItem> Items = FOneSdkStoreChecker::CheckIos();
	FOneSdkStoreChecker::ReportIosToMessageLog(Items);

	int32 Errors = 0;
	int32 Warnings = 0;
	for (const FOneSdkCheckItem& Item : Items)
	{
		Errors += Item.Severity == FOneSdkCheckItem::ESeverity::Error;
		Warnings += Item.Severity == FOneSdkCheckItem::ESeverity::Warning;
	}
	FNotificationInfo Info(FText::Format(LOCTEXT("IosChecked", "ONEsdk: iOS release check - {0} error(s), {1} warning(s)"), Errors, Warnings));
	Info.SubText = LOCTEXT("CheckedSub", "See Message Log > ONEsdk for details");
	Info.ExpireDuration = 6.f;
	Info.bUseSuccessFailIcons = true;
	if (TSharedPtr<SNotificationItem> Item = FSlateNotificationManager::Get().AddNotification(Info))
	{
		Item->SetCompletionState(Errors == 0 ? SNotificationItem::CS_Success : SNotificationItem::CS_Fail);
	}
	return FReply::Handled();
}

FReply FOneSdkSettingsCustomization::OnOpenUserEngineIni()
{
	const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectConfigDir() / TEXT("UserEngine.ini"));
	// Add missing store sections with empty values. Release Check and packaging report them while they are empty
	FOneSdkStoreApplier::AddMissingSigningSections();
	FPlatformProcess::LaunchFileInDefaultExternalApplication(*Path);
	return FReply::Handled();
}

FReply FOneSdkSettingsCustomization::OnCheck(EOneSdkFlavor Flavor)
{
	const TArray<FOneSdkCheckItem> Items = FOneSdkStoreChecker::Check(Flavor);
	FOneSdkStoreChecker::ReportToMessageLog(Flavor, Items);

	int32 Errors = 0;
	int32 Warnings = 0;
	for (const FOneSdkCheckItem& Item : Items)
	{
		Errors += Item.Severity == FOneSdkCheckItem::ESeverity::Error;
		Warnings += Item.Severity == FOneSdkCheckItem::ESeverity::Warning;
	}
	FNotificationInfo Info(FText::Format(LOCTEXT("Checked", "ONEsdk: {0} release check - {1} error(s), {2} warning(s)"), StoreLabel(Flavor), Errors, Warnings));
	Info.SubText = LOCTEXT("CheckedSub", "See Message Log > ONEsdk for details");
	Info.ExpireDuration = 6.f;
	Info.bUseSuccessFailIcons = true;
	if (TSharedPtr<SNotificationItem> Item = FSlateNotificationManager::Get().AddNotification(Info))
	{
		Item->SetCompletionState(Errors == 0 ? SNotificationItem::CS_Success : SNotificationItem::CS_Fail);
	}
	return FReply::Handled();
}

#undef LOCTEXT_NAMESPACE

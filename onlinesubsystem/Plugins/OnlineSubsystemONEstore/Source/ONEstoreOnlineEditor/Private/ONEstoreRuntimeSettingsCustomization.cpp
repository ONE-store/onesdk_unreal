// Copyright One store Co., Ltd.

#include "ONEstoreRuntimeSettingsCustomization.h"
#include "ONEstorePluginConflict.h"
#include "ONEstoreRuntimeSettings.h"
#include "ONEstoreStoreApplier.h"
#include "ONEstoreStoreChecker.h"
#include "ONEstoreStorePackager.h"
#include "DetailCategoryBuilder.h"
#include "DetailLayoutBuilder.h"
#include "DetailWidgetRow.h"
#include "IDetailGroup.h"
#include "IDetailPropertyRow.h"
#include "IPropertyUtilities.h"
#include "Framework/Notifications/NotificationManager.h"
#include "HAL/PlatformProcess.h"
#include "Misc/Paths.h"
#include "Styling/AppStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SComboBox.h"
#include "Widgets/Notifications/SNotificationList.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "ONEstoreOnlineEditor"

namespace
{
	FText StoreLabel(EONEstoreAndroidStore Store)
	{
		switch (Store)
		{
		case EONEstoreAndroidStore::ONEstore:	return LOCTEXT("StoreONEstore", "ONE store");
		case EONEstoreAndroidStore::GooglePlay:	return LOCTEXT("StoreGooglePlay", "Google Play");
		default:								return LOCTEXT("StoreUnknown", "another online subsystem");
		}
	}

	EONEstoreAndroidStore CurrentStore()
	{
		return FONEstoreAndroidStoreSwitcher::DetectCurrentStore();
	}

	// "Applied: ONE store" or "... differs from its profile: ..." - drawn every frame, so keep it cheap (an ini read and string compares)
	FText StatusText()
	{
		FString Detail;
		const EONEstoreAndroidStore Store = FONEstoreAndroidStoreSwitcher::DetectCurrentStore(&Detail);
		if (Store == EONEstoreAndroidStore::Unknown)
		{
			return FText::Format(LOCTEXT("StatusUnknown", "Android builds use another online subsystem ({0}). Click Apply Store."), FText::FromString(Detail));
		}
		const TArray<FString> Mismatches = FONEstoreStoreApplier::FindMismatches(Store);
		if (Mismatches.IsEmpty())
		{
			return FText::Format(LOCTEXT("StatusApplied", "Applied: {0}"), StoreLabel(Store));
		}
		return FText::Format(LOCTEXT("StatusMismatch", "Android builds use {0}, but the project differs from its profile: {1}. Click Apply Store to match."),
			StoreLabel(Store), FText::FromString(FString::Join(Mismatches, TEXT(", "))));
	}

	FSlateColor StatusColor()
	{
		const EONEstoreAndroidStore Store = CurrentStore();
		return Store != EONEstoreAndroidStore::Unknown && FONEstoreStoreApplier::FindMismatches(Store).IsEmpty()
			? FSlateColor::UseForeground()
			: FAppStyle::Get().GetSlateColor(TEXT("Colors.Warning"));
	}

	// Things that break a build for the applied store (store flags, license key)
	FText WarningsText()
	{
		const TArray<FString> Warnings = FONEstoreAndroidStoreSwitcher::Validate(CurrentStore());
		return Warnings.IsEmpty() ? FText::GetEmpty() : FText::FromString(FString::Join(Warnings, TEXT("\n")));
	}

	EVisibility WarningsVisibility()
	{
		return FONEstoreAndroidStoreSwitcher::Validate(CurrentStore()).IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible;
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

TSharedRef<IDetailCustomization> FONEstoreRuntimeSettingsCustomization::MakeInstance()
{
	return MakeShared<FONEstoreRuntimeSettingsCustomization>();
}

void FONEstoreRuntimeSettingsCustomization::CustomizeDetails(IDetailLayoutBuilder& DetailBuilder)
{
	PropertyUtilities = DetailBuilder.GetPropertyUtilities();

	IDetailCategoryBuilder& Category = DetailBuilder.EditCategory(TEXT("Store Profiles"), LOCTEXT("StoreProfilesCategory", "Store Profiles"), ECategoryPriority::Important);

	// The other ONE store plugin in the same project: say so before anything else. Builds are refused (ONEstoreOnlineCommon.Build.cs)
	if (FONEstorePluginConflict::IsOtherPluginEnabled())
	{
		Category.AddCustomRow(LOCTEXT("ConflictFilter", "Plugin Conflict ONEsdk OneSdk"))
			.NameContent()
			[
				NameText(LOCTEXT("ConflictName", "Plugin Conflict"), LOCTEXT("ConflictTip", "OnlineSubsystemONEstore and ONEsdk cannot be used in the same project"))
			]
			.ValueContent()
			.MinDesiredWidth(360.f)
			[
				HelpText(FONEstorePluginConflict::Message(), FAppStyle::Get().GetSlateColor(TEXT("Colors.Error")))
			];
	}

	// Add the profiles by hand so that the status row stays on top
	Category.AddCustomRow(LOCTEXT("StatusFilter", "Status Android Store"))
		.NameContent()
		[
			NameText(LOCTEXT("StatusName", "Status"), LOCTEXT("StatusTip", "Which store Android builds use (Config/Android/AndroidEngine.ini) and whether the Android settings match its profile"))
		]
		.ValueContent()
		.MinDesiredWidth(360.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f)
			[
				SNew(STextBlock)
				.Font(IDetailLayoutBuilder::GetDetailFont())
				.AutoWrapText(true)
				.Text_Static(&StatusText)
				.ColorAndOpacity_Static(&StatusColor)
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f)
			[
				SNew(STextBlock)
				.Font(IDetailLayoutBuilder::GetDetailFont())
				.AutoWrapText(true)
				.Text_Static(&WarningsText)
				.Visibility_Static(&WarningsVisibility)
				.ColorAndOpacity(FAppStyle::Get().GetSlateColor(TEXT("Colors.Warning")))
			]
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
					"Add KeyStorePassword= and KeyPassword= for each store's keystore under [ONEstoreSigning.ONEstore] and [ONEstoreSigning.GooglePlay], "
					"even when both stores use the same keystore. Apply Store and the Build buttons copy that store's values into the Android settings."),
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
					.OnClicked_Static(&FONEstoreRuntimeSettingsCustomization::OnOpenUserEngineIni)
				]
			]
		];

	// One group per store: the profile fields plus that store's own settings (ONE store License Key and Test Store).
	// The ini keys stay where they are (LicenseKey and DevOption are outside the profile)
	auto AddStoreGroup = [&DetailBuilder, &Category](FName ProfileName, const FText& Label) -> IDetailGroup&
	{
		TSharedRef<IPropertyHandle> Profile = DetailBuilder.GetProperty(ProfileName);
		DetailBuilder.HideProperty(Profile);
		IDetailGroup& Group = Category.AddGroup(ProfileName, Label);
		uint32 NumChildren = 0;
		Profile->GetNumChildren(NumChildren);
		for (uint32 Index = 0; Index < NumChildren; ++Index)
		{
			Group.AddPropertyRow(Profile->GetChildHandle(Index).ToSharedRef());
		}
		Group.ToggleExpansion(true);
		return Group;
	};
	IDetailGroup& ONEstoreGroup = AddStoreGroup(GET_MEMBER_NAME_CHECKED(UONEstoreRuntimeSettings, ONEstoreProfile), StoreLabel(EONEstoreAndroidStore::ONEstore));
	TSharedRef<IPropertyHandle> LicenseKey = DetailBuilder.GetProperty(GET_MEMBER_NAME_CHECKED(UONEstoreRuntimeSettings, LicenseKey));
	DetailBuilder.HideProperty(LicenseKey);
	ONEstoreGroup.AddPropertyRow(LicenseKey);
	TSharedRef<IPropertyHandle> DevOption = DetailBuilder.GetProperty(GET_MEMBER_NAME_CHECKED(UONEstoreRuntimeSettings, DevOption));
	DetailBuilder.HideProperty(DevOption);
	AddTestStoreRow(ONEstoreGroup, DevOption);
	AddStoreGroup(GET_MEMBER_NAME_CHECKED(UONEstoreRuntimeSettings, GooglePlayProfile), StoreLabel(EONEstoreAndroidStore::GooglePlay));

	auto MakeButton = [](const FText& Label, const FText& Tooltip, TFunction<FReply()> OnClicked)
	{
		return SNew(SButton)
			.IsFocusable(false)
			.Text(Label)
			.ToolTipText(Tooltip)
			.OnClicked_Lambda(MoveTemp(OnClicked));
	};
	Category.AddCustomRow(LOCTEXT("ApplyFilter", "Apply Store Switch Android"))
		.NameContent()
		[
			NameText(LOCTEXT("ApplyName", "Apply Store"), LOCTEXT("ApplyNameTip",
				"Wires Android builds to the store (Config/Android/AndroidEngine.ini, Enable Google Play Support) and applies its profile: "
				"package name, app name, icon, signing key and version (DefaultEngine.ini, Build/Android/res). You can then package from the editor as usual. "
				"Packaging from the editor's own Package menu keeps the ONE store plugin in Google Play builds (switched off by ini); Build Test APK / Build Release AAB below leave it out."))
		]
		.ValueContent()
		.MinDesiredWidth(360.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 2.f, 4.f, 2.f)
			[
				MakeButton(StoreLabel(EONEstoreAndroidStore::ONEstore), LOCTEXT("ApplyONEstoreTip", "ONE store subsystem on, Google Play IAP off, apply the ONE store profile"),
					[this]() { return OnApply(EONEstoreAndroidStore::ONEstore); })
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 2.f)
			[
				MakeButton(StoreLabel(EONEstoreAndroidStore::GooglePlay), LOCTEXT("ApplyGooglePlayTip", "Google Play IAP on, ONE store subsystem off, apply the Google Play profile"),
					[this]() { return OnApply(EONEstoreAndroidStore::GooglePlay); })
			]
		];

	// The buttons below handle only the applied store. For another store, use Apply Store first
	auto CurrentButton = [](TFunction<FText(EONEstoreAndroidStore)> Label, TFunction<FText(EONEstoreAndroidStore)> Tooltip, TFunction<void(EONEstoreAndroidStore)> OnClicked)
	{
		return SNew(SButton)
			.IsFocusable(false)
			.Text_Lambda([Label]() { return Label(CurrentStore()); })
			.ToolTipText_Lambda([Tooltip]()
			{
				const EONEstoreAndroidStore Store = CurrentStore();
				return Store == EONEstoreAndroidStore::Unknown ? LOCTEXT("UnknownTip", "Apply ONE store or Google Play first.") : Tooltip(Store);
			})
			.IsEnabled_Lambda([]() { return CurrentStore() != EONEstoreAndroidStore::Unknown && !FONEstoreStorePackager::IsPackaging(); })
			.OnClicked_Lambda([OnClicked]() { OnClicked(CurrentStore()); return FReply::Handled(); });
	};

	Category.AddCustomRow(LOCTEXT("CheckFilter", "Release Check"))
		.NameContent()
		[
			NameText(LOCTEXT("CheckName", "Release Check"), LOCTEXT("CheckNameTip", "Checks that a store build can be made for the applied store: package name, version, icon, signing keystore and passwords, license key, test settings. Results go to Message Log > ONE store."))
		]
		.ValueContent()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 2.f)
			[
				CurrentButton(
					[](EONEstoreAndroidStore Store) { return FText::Format(LOCTEXT("CheckButton", "{0} Release Check"), StoreLabel(Store)); },
					[](EONEstoreAndroidStore Store) { return FText::Format(LOCTEXT("CheckButtonTip", "Release check with the {0} profile"), StoreLabel(Store)); },
					[](EONEstoreAndroidStore Store) { OnCheck(Store); })
			]
		];

	// Packaging: test APK (Development) and store upload AAB (Shipping), both through Scripts/PackageForStore.ps1
	Category.AddCustomRow(LOCTEXT("TestApkFilter", "Package Build Test APK Development"))
		.NameContent()
		[
			NameText(LOCTEXT("TestApkName", "Build Test APK"), LOCTEXT("TestApkNameTip", "Builds a Development APK of the applied store for device testing with Scripts/PackageForStore.ps1 (Google Play builds leave the ONE store plugin out). Output: Build/Packages/<Store>-Development/"))
		]
		.ValueContent()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 2.f)
			[
				CurrentButton(
					[](EONEstoreAndroidStore Store) { return FText::Format(LOCTEXT("TestApkButton", "Build {0} Test APK"), StoreLabel(Store)); },
					[](EONEstoreAndroidStore Store) { return FText::Format(LOCTEXT("TestApkButtonTip", "{0} test APK"), StoreLabel(Store)); },
					[](EONEstoreAndroidStore Store) { FONEstoreStorePackager::Package(Store, false); })
			]
		];
	Category.AddCustomRow(LOCTEXT("ReleaseAabFilter", "Package Build Release AAB Shipping"))
		.NameContent()
		[
			NameText(LOCTEXT("ReleaseAabName", "Build Release AAB"), LOCTEXT("ReleaseAabNameTip", "Builds a Shipping AAB for uploading to the applied store with Scripts/PackageForStore.ps1. Runs Release Check first and stops on errors, signs with the store's key, and packs game data into the bundle. Output: Build/Packages/<Store>-Shipping/"))
		]
		.ValueContent()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 2.f)
			[
				CurrentButton(
					[](EONEstoreAndroidStore Store) { return FText::Format(LOCTEXT("ReleaseAabButton", "Build {0} Release AAB"), StoreLabel(Store)); },
					[](EONEstoreAndroidStore Store) { return FText::Format(LOCTEXT("ReleaseAabButtonTip", "{0} AAB for store upload"), StoreLabel(Store)); },
					[](EONEstoreAndroidStore Store) { FONEstoreStorePackager::Package(Store, true); })
			]
		];
}

void FONEstoreRuntimeSettingsCustomization::AddTestStoreRow(IDetailGroup& Group, TSharedRef<IPropertyHandle> DevOption)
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
		.FilterString(LOCTEXT("TestStoreFilter", "Test Store DevOption dev_option Global"))
		.NameContent()
		[
			NameText(LOCTEXT("TestStoreName", "Test Store"), LOCTEXT("TestStoreNameTip", "ONE store test environment (onestore:dev_option). DevOption in DefaultEngine.ini."))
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

FReply FONEstoreRuntimeSettingsCustomization::OnApply(EONEstoreAndroidStore Store)
{
	TArray<FString> Log;
	const bool bOk = FONEstoreStoreApplier::Apply(Store, Log);
	if (Log.IsEmpty())
	{
		Log.Add(TEXT("Nothing changed."));
	}

	FNotificationInfo Info(bOk ? FText::Format(LOCTEXT("Applied", "ONE store: {0} applied"), StoreLabel(Store)) : LOCTEXT("ApplyFailed", "ONE store: Failed to apply store settings"));
	Info.SubText = FText::FromString(FString::Join(Log, TEXT("\n")));
	Info.ExpireDuration = bOk ? 6.f : 10.f;
	Info.bUseSuccessFailIcons = true;
	if (TSharedPtr<SNotificationItem> Item = FSlateNotificationManager::Get().AddNotification(Info))
	{
		Item->SetCompletionState(bOk ? SNotificationItem::CS_Success : SNotificationItem::CS_Fail);
	}

	// Enable Google Play Support and the profile fields may have changed
	if (PropertyUtilities.IsValid())
	{
		PropertyUtilities->ForceRefresh();
	}
	return FReply::Handled();
}

FReply FONEstoreRuntimeSettingsCustomization::OnOpenUserEngineIni()
{
	const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectConfigDir() / TEXT("UserEngine.ini"));
	// Add missing store sections with empty values. Release Check and packaging report them while they are empty
	FONEstoreStoreApplier::AddMissingSigningSections();
	FPlatformProcess::LaunchFileInDefaultExternalApplication(*Path);
	return FReply::Handled();
}

FReply FONEstoreRuntimeSettingsCustomization::OnCheck(EONEstoreAndroidStore Store)
{
	const TArray<FONEstoreCheckItem> Items = FONEstoreStoreChecker::Check(Store);
	FONEstoreStoreChecker::ReportToMessageLog(Store, Items);

	int32 Errors = 0;
	int32 Warnings = 0;
	for (const FONEstoreCheckItem& Item : Items)
	{
		Errors += Item.Severity == FONEstoreCheckItem::ESeverity::Error;
		Warnings += Item.Severity == FONEstoreCheckItem::ESeverity::Warning;
	}
	FNotificationInfo Info(FText::Format(LOCTEXT("Checked", "ONE store: {0} release check - {1} error(s), {2} warning(s)"), StoreLabel(Store), Errors, Warnings));
	Info.SubText = LOCTEXT("CheckedSub", "See Message Log > ONE store for details");
	Info.ExpireDuration = 6.f;
	Info.bUseSuccessFailIcons = true;
	if (TSharedPtr<SNotificationItem> Item = FSlateNotificationManager::Get().AddNotification(Info))
	{
		Item->SetCompletionState(Errors == 0 ? SNotificationItem::CS_Success : SNotificationItem::CS_Fail);
	}
	return FReply::Handled();
}

#undef LOCTEXT_NAMESPACE

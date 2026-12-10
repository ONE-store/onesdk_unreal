// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "IDetailCustomization.h"
#include "Input/Reply.h"
#include "OneSdkSettings.h"

class IDetailGroup;
class IPropertyHandle;

/**
 * Project Settings > Plugins > ONEsdk.
 *  - Android Store Profiles: the status row, the Apply Store, Release Check and Build buttons, and the Test Store dropdown
 *  - iOS Store Profile: the profile fields and the Release Check and Build buttons. iOS has one store, so there is no status and no
 *    Apply button: an edit is written to the iOS project settings right away (OnIosProfileEdited)
 */
class FOneSdkSettingsCustomization : public IDetailCustomization
{
public:
	static TSharedRef<IDetailCustomization> MakeInstance();

	virtual void CustomizeDetails(IDetailLayoutBuilder& DetailBuilder) override;

	/** Writes the iOS store profile to the iOS project settings and the app icons, and shows what changed. Called when the profile is edited */
	static void OnIosProfileEdited();

private:
	/** Shows OneStoreDevOption as the Test Store dropdown: only None (empty) and Global (onestore_01) */
	void AddTestStoreRow(IDetailGroup& Group, TSharedRef<IPropertyHandle> DevOption);

	/** Lays out the iOS Store Profile category */
	void CustomizeIos(IDetailLayoutBuilder& DetailBuilder);

	static FReply OnApply(EOneSdkFlavor Flavor);
	static FReply OnCheck(EOneSdkFlavor Flavor);
	static FReply OnCheckIos();
	static FReply OnOpenUserEngineIni();

	/** Dropdown items (dev_option values). SComboBox points to this array, so this object owns it */
	TArray<TSharedPtr<FString>> TestStoreOptions;
};

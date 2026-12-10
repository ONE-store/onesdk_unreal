// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "IDetailCustomization.h"
#include "ONEstoreAndroidStoreSwitcher.h"

class IDetailGroup;
class IPropertyHandle;
class IPropertyUtilities;

/**
 * Store Profiles on Project Settings > Plugins > ONE store Online Subsystem:
 * status of the applied store, where the signing passwords go, the ONE store and Google Play profiles (with the ONE store
 * License Key and Test Store), and the Apply Store, Release Check, Build Test APK and Build Release AAB buttons.
 */
class FONEstoreRuntimeSettingsCustomization : public IDetailCustomization
{
public:
	static TSharedRef<IDetailCustomization> MakeInstance();

	//~ IDetailCustomization
	virtual void CustomizeDetails(IDetailLayoutBuilder& DetailBuilder) override;

private:
	/** Shows DevOption as the Test Store dropdown: only None (empty) and Global (onestore_01) */
	void AddTestStoreRow(IDetailGroup& Group, TSharedRef<IPropertyHandle> DevOption);

	FReply OnApply(EONEstoreAndroidStore Store);
	static FReply OnOpenUserEngineIni();
	static FReply OnCheck(EONEstoreAndroidStore Store);

	/** Dropdown items (dev_option values). SComboBox points to this array, so this object owns it */
	TArray<TSharedPtr<FString>> TestStoreOptions;

	TSharedPtr<IPropertyUtilities> PropertyUtilities;
};

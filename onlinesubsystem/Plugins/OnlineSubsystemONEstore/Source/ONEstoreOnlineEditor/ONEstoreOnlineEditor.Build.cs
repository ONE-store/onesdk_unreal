// Copyright One store Co., Ltd.

using UnrealBuildTool;

/// <summary>
/// Editor-only helpers for the ONE store online subsystem: Store Profiles in
/// Project Settings > Plugins > ONE store Online Subsystem (Status, Apply Store, Release Check, Build Test APK / Release AAB
/// through Scripts/PackageForStore.ps1), the ONEstore.SwitchAndroidStore console command and the ONEstoreApplyStore commandlet.
/// </summary>
public class ONEstoreOnlineEditor : ModuleRules
{
	public ONEstoreOnlineEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"Slate",
			"SlateCore",
			"InputCore",
			"PropertyEditor",
			"DeveloperSettings",
			"AndroidRuntimeSettings",
			"ImageCore",
			"Json",
			"MessageLog",
			"Projects",
			"UnrealEd",
			"ONEstoreOnlineCommon"
		});
	}
}

// Copyright One store Co., Ltd.

using UnrealBuildTool;

// Editor only: Android Store Profiles and iOS Store Profile in Project Settings > Plugins > ONEsdk (Apply Store, Release Check, Build buttons) and the OneSdkApplyStore commandlet
public class OneSdkEditor : ModuleRules
{
	public OneSdkEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateDependencyModuleNames.AddRange(
			new string[]
			{
				"Core",
				"CoreUObject",
				"Engine",
				"DeveloperSettings",
				"ImageCore",
				"InputCore",
				"Json",
				"Slate",
				"SlateCore",
				"PropertyEditor",
				"UnrealEd",
				"AndroidRuntimeSettings",
				"MessageLog",
				"Projects",
				"UATHelper",
				"OneSdk",
			}
		);
	}
}

// Copyright One store Co., Ltd.

using System.IO;
using UnrealBuildTool;

/// <summary>
/// Android-only Online Subsystem implementation for ONE store in-app purchase.
/// The module name must be "OnlineSubsystem" + the DefaultPlatformService string ("ONEstore"):
/// FOnlineSubsystemModule derives the module to load from that name.
/// </summary>
public class OnlineSubsystemONEstore : ModuleRules
{
	public OnlineSubsystemONEstore(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDefinitions.Add("ONLINESUBSYSTEMONESTORE_PACKAGE=1");

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"CoreOnline",
			"OnlineSubsystem",
			"Json",
			"DeveloperSettings",
			"AndroidRuntimeSettings",
			"ONEstoreOnlineCommon"
		});

		if (Target.Platform == UnrealTargetPlatform.Android)
		{
			string PluginPath = Utils.MakePathRelativeTo(ModuleDirectory, Target.RelativeEnginePath);
			AdditionalPropertiesForReceipt.Add("AndroidPlugin", Path.Combine(PluginPath, "OnlineSubsystemONEstore_UPL.xml"));
		}
	}
}

// Copyright One store Co., Ltd.

using UnrealBuildTool;

public class OneSdkFacadeDemo : ModuleRules
{
	public OneSdkFacadeDemo(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"UMG",
			"Slate",
			"SlateCore",
			"OneSdk"
		});

		PrivateDependencyModuleNames.AddRange(new string[] {
			"ApplicationCore",	// Copying the log and the receipt (FPlatformApplicationMisc::ClipboardCopy)
			"Json"				// Copying the receipt (JSON for server verification)
		});

		PublicIncludePaths.Add("OneSdkFacadeDemo");
	}
}

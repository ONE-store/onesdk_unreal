// Copyright One store Co., Ltd.

using System.Linq;
using EpicGames.Core;
using UnrealBuildTool;

public class OneStoreIapOssDemo : ModuleRules
{
	public OneStoreIapOssDemo(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"UMG",
			"Slate",
			"SlateCore",
			"CoreOnline",
			"OnlineSubsystem",
			"OnlineSubsystemUtils",
			"Json"               // FPurchaseReceipt derives from FJsonSerializable
		});

		// Log panel 복사 (FPlatformApplicationMisc::ClipboardCopy)
		PrivateDependencyModuleNames.Add("ApplicationCore");

		// Google Play packages built by Scripts/PackageForStore.ps1 leave the ONE store plugin out (the script switches it off
		// in the .uproject while the Android game target builds), so no ONE store code ships in them. Depend on the plugin's
		// Common module (BP helper library) only when the plugin is part of this target, and compile the ONE store-only parts
		// out otherwise.
		bool bWithONEstore = IsPluginEnabled(Target, "OnlineSubsystemONEstore");
		if (bWithONEstore)
		{
			PublicDependencyModuleNames.Add("ONEstoreOnlineCommon");
		}
		PrivateDefinitions.Add("WITH_ONESTORE_ONLINE=" + (bWithONEstore ? "1" : "0"));
	}

	static bool IsPluginEnabled(ReadOnlyTargetRules Target, string PluginName)
	{
		if (Target.DisablePlugins.Contains(PluginName, System.StringComparer.OrdinalIgnoreCase))
		{
			return false; // -DisablePlugin= (source-built engines only)
		}
		if (Target.ProjectFile != null)
		{
			ProjectDescriptor Project = ProjectDescriptor.FromFile(Target.ProjectFile);
			PluginReferenceDescriptor Reference = Project.Plugins?.FirstOrDefault(P => P.Name.Equals(PluginName, System.StringComparison.OrdinalIgnoreCase));
			if (Reference != null)
			{
				return Reference.bEnabled;
			}
		}
		return true;
	}
}

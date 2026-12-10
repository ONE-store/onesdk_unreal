// Copyright One store Co., Ltd.

using System;
using System.IO;
using System.Linq;
using EpicGames.Core;
using UnrealBuildTool;

public class OneSdk : ModuleRules
{
	// Same section as the settings screen (Project Settings > Plugins > ONEsdk)
	private const string SettingsSection = "/Script/OneSdk.OneSdkSettings";

	// Environment variable that changes the build configuration - overrides the setting (for build scripts)
	private const string FlavorEnvironmentVariable = "ONESDK_FLAVOR";

	public OneSdk(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(
			new string[]
			{
				"Core",
				"CoreUObject",
				"Engine",
				"DeveloperSettings",
			}
		);

		PrivateDependencyModuleNames.AddRange(
			new string[]
			{
				"Json",
			}
		);

		// OnlineSubsystemONEstore is the other ONE store plugin, and a project uses one of the two: both write the same Android
		// project settings and both handle the same ONE store purchases. The project would not compile with both anyway
		// (the header tool rejects enums whose names differ only in letter case), so stop here and say why
		if (!Target.bGenerateProjectFiles && IsProjectPluginEnabled(Target, "OnlineSubsystemONEstore"))
		{
			throw new BuildException("ONEsdk: the OnlineSubsystemONEstore plugin is also enabled in this project. Use only one of the two ONE store plugins - both write the same Android project settings and handle the same ONE store purchases, and they do not compile together. Disable one of them and build again: set its \"Enabled\" to false in the Plugins list of the .uproject, or remove its folder from Plugins.");
		}

		// Flavor picks the Android store adapters. An iOS build has one store (App Store) and never the Android stores
		bool bIsIOS = Target.Platform == UnrealTargetPlatform.IOS;
		string Flavor = ReadFlavor(Target);
		bool bWithOneStore = !bIsIOS && (Flavor == "All" || Flavor == "OneStore");
		bool bWithGooglePlay = !bIsIOS && (Flavor == "All" || Flavor == "GooglePlay");
		bool bWithAppStore = bIsIOS;

		// Stores in this build - public so app code can branch with #if
		PublicDefinitions.Add("ONESDK_WITH_ONESTORE=" + (bWithOneStore ? "1" : "0"));
		PublicDefinitions.Add("ONESDK_WITH_GOOGLEPLAY=" + (bWithGooglePlay ? "1" : "0"));
		PublicDefinitions.Add("ONESDK_WITH_APPSTORE=" + (bWithAppStore ? "1" : "0"));

		if (Target.Platform == UnrealTargetPlatform.Android)
		{
			PrivateDependencyModuleNames.Add("Launch");

			// The neutral implementation is always included; store adapters (Java, Gradle dependencies, manifest) only for stores in the Flavor.
			// Java files and SDKs of excluded adapters do not go into the APK.
			string PluginPath = Utils.MakePathRelativeTo(ModuleDirectory, Target.RelativeEnginePath);
			AdditionalPropertiesForReceipt.Add("AndroidPlugin", Path.Combine(PluginPath, "OneSdk_UPL.xml"));
			if (bWithOneStore)
			{
				AdditionalPropertiesForReceipt.Add("AndroidPlugin", Path.Combine(PluginPath, "OneSdk_OneStore_UPL.xml"));
			}
			if (bWithGooglePlay)
			{
				AdditionalPropertiesForReceipt.Add("AndroidPlugin", Path.Combine(PluginPath, "OneSdk_GooglePlay_UPL.xml"));
			}
		}
		else if (Target.Platform == UnrealTargetPlatform.IOS)
		{
			// ONEsdk iOS ships as dynamic Swift xcframeworks. They are bundled with the plugin (Source/ThirdParty/OneSdkIOS,
			// updated with UpdateFrameworks.sh), linked into the executable and embedded in the .app.
			// The Swift runtime comes from the OS; the Swift module only adds the linker search paths.
			PrivateDependencyModuleNames.Add("Swift");

			string FrameworkDir = Path.GetFullPath(Path.Combine(ModuleDirectory, "..", "ThirdParty", "OneSdkIOS"));
			foreach (string FrameworkName in IOSFrameworks)
			{
				PublicAdditionalFrameworks.Add(
					new Framework(
						FrameworkName,
						Path.Combine(FrameworkDir, FrameworkName + ".xcframework.zip"),
						Framework.FrameworkMode.LinkAndCopy
					)
				);
			}
		}

		Console.WriteLine("OneSdk: Flavor={0} (ONEstore={1}, GooglePlay={2}, AppStore={3})", Flavor, bWithOneStore, bWithGooglePlay, bWithAppStore);
	}

	// ONEsdk iOS frameworks the plugin links (core + purchase). Keep in sync with UpdateFrameworks.sh.
	private static readonly string[] IOSFrameworks = { "OneSDKCore", "OneSDKPurchaseAPI", "OneSDK", "OneSDKPurchase" };

	/// <summary>
	/// Whether the project enables a plugin: its entry in the .uproject, or, for a plugin in the project's Plugins folder that has
	/// no entry, the plugin's own EnabledByDefault (on unless set to false)
	/// </summary>
	private static bool IsProjectPluginEnabled(ReadOnlyTargetRules Target, string PluginName)
	{
		if (Target.ProjectFile == null || Target.DisablePlugins.Contains(PluginName, StringComparer.OrdinalIgnoreCase))
		{
			return false;
		}
		ProjectDescriptor Project = ProjectDescriptor.FromFile(Target.ProjectFile);
		PluginReferenceDescriptor Reference = Project.Plugins?.FirstOrDefault(P => P.Name.Equals(PluginName, StringComparison.OrdinalIgnoreCase));
		if (Reference != null)
		{
			return Reference.bEnabled;
		}
		DirectoryReference PluginsDir = DirectoryReference.Combine(Target.ProjectFile.Directory, "Plugins");
		if (!DirectoryReference.Exists(PluginsDir))
		{
			return false;
		}
		FileReference PluginFile = DirectoryReference.EnumerateFiles(PluginsDir, PluginName + ".uplugin", SearchOption.AllDirectories).FirstOrDefault();
		return PluginFile != null && (PluginDescriptor.FromFile(PluginFile).bEnabledByDefault ?? true);
	}

	private static string ReadFlavor(ReadOnlyTargetRules Target)
	{
		string Flavor = Environment.GetEnvironmentVariable(FlavorEnvironmentVariable);
		if (string.IsNullOrEmpty(Flavor))
		{
			DirectoryReference ProjectDir = Target.ProjectFile != null ? Target.ProjectFile.Directory : null;
			ConfigHierarchy Ini = ConfigCache.ReadHierarchy(ConfigHierarchyType.Engine, ProjectDir, Target.Platform);
			Ini.GetString(SettingsSection, "Flavor", out Flavor);
		}

		foreach (string Known in new string[] { "All", "OneStore", "GooglePlay" })
		{
			if (string.Equals(Flavor, Known, StringComparison.OrdinalIgnoreCase))
			{
				return Known;
			}
		}

		if (!string.IsNullOrEmpty(Flavor))
		{
			Console.WriteLine("OneSdk: unknown Flavor '{0}' — using All", Flavor);
		}
		return "All";
	}
}

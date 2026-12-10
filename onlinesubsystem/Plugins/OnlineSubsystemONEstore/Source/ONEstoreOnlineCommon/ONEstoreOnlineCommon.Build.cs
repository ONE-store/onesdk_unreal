// Copyright One store Co., Ltd.

using System;
using System.IO;
using System.Linq;
using EpicGames.Core;
using UnrealBuildTool;

/// <summary>
/// Platform-independent half of the ONE store online subsystem plugin: project settings,
/// shared enums, the commerce-extensions modular feature interface and the Blueprint library.
/// Compiled everywhere so the editor can show settings and Blueprint nodes.
/// </summary>
public class ONEstoreOnlineCommon : ModuleRules
{
	public ONEstoreOnlineCommon(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// ONEsdk (the OneSdk plugin) is the other ONE store plugin, and a project uses one of the two: both write the same Android
		// project settings and both handle the same ONE store purchases. The project would not compile with both anyway
		// (the header tool rejects enums whose names differ only in letter case), so stop here and say why.
		// This module is part of every target, so the check runs for the editor too
		if (!Target.bGenerateProjectFiles && IsProjectPluginEnabled(Target, "OneSdk"))
		{
			throw new BuildException("OnlineSubsystemONEstore: the ONEsdk plugin (OneSdk) is also enabled in this project. Use only one of the two ONE store plugins - both write the same Android project settings and handle the same ONE store purchases, and they do not compile together. Disable one of them and build again: set its \"Enabled\" to false in the Plugins list of the .uproject, or remove its folder from Plugins.");
		}

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"DeveloperSettings",
			"CoreOnline",
			"OnlineSubsystem",   // FOnlineStoreOffer / FPurchaseReceipt in ONEstoreCommerceTypes.h
			"Json"               // FJsonSerializable
		});
	}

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
}

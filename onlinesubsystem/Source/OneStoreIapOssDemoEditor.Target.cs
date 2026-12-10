// Copyright One store Co., Ltd.

using UnrealBuildTool;
using System.Collections.Generic;

public class OneStoreIapOssDemoEditorTarget : TargetRules
{
	public OneStoreIapOssDemoEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.Add("OneStoreIapOssDemo");
	}
}

// Copyright One store Co., Ltd.

using UnrealBuildTool;
using System.Collections.Generic;

public class OneStoreIapOssDemoTarget : TargetRules
{
	public OneStoreIapOssDemoTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.Add("OneStoreIapOssDemo");
	}
}

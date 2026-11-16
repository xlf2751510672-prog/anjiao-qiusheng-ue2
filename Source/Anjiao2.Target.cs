// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;
using System.Collections.Generic;

public class Anjiao2Target : TargetRules
{
	public Anjiao2Target(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		// R1（重建编排计划）：业务五模块搬入；AnjiaoEditor（Type=Editor）不进 Game/Shipping（B-5）。
		ExtraModuleNames.AddRange(new string[]
		{
			"Anjiao2",
			"AnjiaoCore",
			"AnjiaoSim",
			"AnjiaoSave",
			"AnjiaoPresentation",
			"AnjiaoGame"
		});
	}
}

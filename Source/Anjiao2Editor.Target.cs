// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;
using System.Collections.Generic;

public class Anjiao2EditorTarget : TargetRules
{
	public Anjiao2EditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		// R1（重建编排计划）：业务六模块搬入，模板模块 Anjiao2 保留作表现层基类来源。
		// AnjiaoEditor 为 Type=Editor，仅进 Editor 目标（ARC-TOPOLOGY B-5）。
		ExtraModuleNames.AddRange(new string[]
		{
			"Anjiao2",
			"AnjiaoCore",
			"AnjiaoSim",
			"AnjiaoSave",
			"AnjiaoPresentation",
			"AnjiaoGame",
			"AnjiaoEditor"
		});
	}
}

// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class Anjiao2 : ModuleRules
{
	public Anjiao2(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"Slate"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { });

		PublicIncludePaths.AddRange(new string[] {
			"Anjiao2",
			"Anjiao2/Variant_Platforming",
			"Anjiao2/Variant_Platforming/Animation",
			"Anjiao2/Variant_Combat",
			"Anjiao2/Variant_Combat/AI",
			"Anjiao2/Variant_Combat/Animation",
			"Anjiao2/Variant_Combat/Gameplay",
			"Anjiao2/Variant_Combat/Interfaces",
			"Anjiao2/Variant_Combat/UI",
			"Anjiao2/Variant_SideScrolling",
			"Anjiao2/Variant_SideScrolling/AI",
			"Anjiao2/Variant_SideScrolling/Gameplay",
			"Anjiao2/Variant_SideScrolling/Interfaces",
			"Anjiao2/Variant_SideScrolling/UI"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}

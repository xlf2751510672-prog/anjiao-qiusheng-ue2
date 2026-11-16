// AnjiaoPresentation · MOD-UI + MOD-INP + Actor/Component assembly + feedback.
// ADR-S-0002 结论2 + ARC-TOPOLOGY B-1: depends on AnjiaoCore/Engine/UMG/EnhancedInput.
// MUST NOT depend on AnjiaoSim — it talks to the simulation only through Core interfaces + EVT,
// never by including AnjiaoSim internal headers (compile-time enforced by the missing dependency).
using UnrealBuildTool;

public class AnjiaoPresentation : ModuleRules
{
	public AnjiaoPresentation(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"AnjiaoCore",
			"UMG",
			"EnhancedInput",
			"InputCore"
		});
	}
}
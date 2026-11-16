// AnjiaoCore · TYP-*/RUN-* data shapes + ALL API/EVT abstract interface declarations.
// ADR-S-0002 结论2: may depend only on Core/CoreUObject/Engine. No Actor logic, no UI, no implementations.
using UnrealBuildTool;

public class AnjiaoCore : ModuleRules
{
	public AnjiaoCore(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine"
		});
	}
}
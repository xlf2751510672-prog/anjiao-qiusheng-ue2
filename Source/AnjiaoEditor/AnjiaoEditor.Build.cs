// AnjiaoEditor · import & validation tools: requirements 30-DATA -> DataTable import, asset-ledger checks, docs/ script entry.
// ADR-S-0002 结论2 + ARC-TOPOLOGY B-5: Type=Editor (see .uproject), depends on AnjiaoCore + UnrealEd.
// Never linked into the Game/Shipping target (excluded from Anjiao.Target.cs).
using UnrealBuildTool;

public class AnjiaoEditor : ModuleRules
{
	public AnjiaoEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"AnjiaoCore",
			"UnrealEd"
		});
	}
}
// AnjiaoGame · project main module: World/GameMode/assembly root; injects AnjiaoSim impls into AnjiaoCore interfaces.
// ADR-S-0002 结论2 + ARC-TOPOLOGY B-4/D-7: may depend on all modules, but holds NO business rules — assembly only.
// The single assembly root (D-7) lives here; API-* impl pointer assignment must grep to exactly 1 site project-wide.
using UnrealBuildTool;

public class AnjiaoGame : ModuleRules
{
	public AnjiaoGame(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"AnjiaoCore",
			"AnjiaoSim",
			"AnjiaoSave",
			"AnjiaoPresentation",
			"Anjiao2", // R4：模板模块（表现层基类 AAnjiao2Character 来源；单向依赖 业务→模板，计划第九节）
			"UMG",
			"EnhancedInput"
		});
	}
}
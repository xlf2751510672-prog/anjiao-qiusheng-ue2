// AnjiaoSim · implementations of the 11 logic modules + ARC-RNG / damage pipeline (the ONLY implementation site).
// ADR-S-0002 结论2 + ARC-TOPOLOGY B-2: depends on AnjiaoCore/Engine/NavigationSystem.
// MUST NOT depend on Slate/SlateCore/UMG/EnhancedInput — the simulation layer never knows UI exists.
// C7：AnjiaoSave 依赖单向合规（Sim→Save→Core；B-3 约束 Save 只依赖 Core，不受影响）——
//      C7 自动化测试在 Sim 侧需直构 Save 会话/桥夹具；生产 Sim 代码不 include Save 头（桥接口在 Core）。
using UnrealBuildTool;

public class AnjiaoSim : ModuleRules
{
	public AnjiaoSim(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// C8：禁用 unity 合并。测试文件（Private/Tests/*.cpp）各自用匿名命名空间承载夹具
		// （Flags/MakeFixtureCfg/FAnjiaoTestClockHost 等），unity 把多文件并到同一翻译单元会致符号重定义。
		// 每个测试文件本就是独立翻译单元（匿名命名空间是惯用法），独立编译消除冲突；生产代码不受影响。
		bUseUnity = false;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"AnjiaoCore",
			"AnjiaoSave",
			"NavigationSystem"
		});
	}
}
using UnrealBuildTool;

// Automation tests for the pure logic module. Editor only; never packaged.
public class CenizaLogicTests : ModuleRules
{
	public CenizaLogicTests(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PrivateDependencyModuleNames.AddRange(new string[] { "Core", "CenizaLogic" });
	}
}

using UnrealBuildTool;

// Automation tests for the pure logic module. Editor only; never packaged.
public class CenizaLogicTests : ModuleRules
{
	public CenizaLogicTests(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		// Each file compiles on its own: file-local names never collide, whatever files are being edited.
		bUseUnity = false;
		PrivateDependencyModuleNames.AddRange(new string[] { "Core", "CenizaLogic" });
	}
}

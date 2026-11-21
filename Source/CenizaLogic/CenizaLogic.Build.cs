using UnrealBuildTool;

// Pure game rules. Depends only on Core: no UObject, Engine, rendering or platform code.
public class CenizaLogic : ModuleRules
{
	public CenizaLogic(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.Add("Core");
	}
}

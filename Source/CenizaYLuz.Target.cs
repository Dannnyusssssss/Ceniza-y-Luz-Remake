using UnrealBuildTool;

public class CenizaYLuzTarget : TargetRules
{
	public CenizaYLuzTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new string[] { "CenizaLogic", "CenizaYLuz" });
	}
}

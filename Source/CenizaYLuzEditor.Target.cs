using UnrealBuildTool;

public class CenizaYLuzEditorTarget : TargetRules
{
	public CenizaYLuzEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new string[] { "CenizaLogic", "CenizaYLuz", "CenizaLogicTests" });
	}
}

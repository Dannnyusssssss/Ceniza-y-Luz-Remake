using UnrealBuildTool;

// Game module: actors, components, subsystems, camera, input and UI that wrap the pure logic.
public class CenizaYLuz : ModuleRules
{
	public CenizaYLuz(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "ApplicationCore", "CenizaLogic" });
		// Slate: the screens (built in code) and the application focus events (the game pauses when the window loses the focus).
		PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
	}
}

using UnrealBuildTool;

// Game module: actors, components, subsystems, camera, input and UI that wrap the pure logic.
public class CenizaYLuz : ModuleRules
{
	public CenizaYLuz(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		// Each file compiles on its own: file-local names never collide, whatever files are being edited.
		bUseUnity = false;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "ApplicationCore", "CenizaLogic" });
		// Slate: the screens (built in code) and the application focus events (the game pauses when the window loses the focus).
		PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
		// Enemies: walking over the NavMesh; EngineSettings: the project's default map (official modules, no network).
		PrivateDependencyModuleNames.AddRange(new string[] { "NavigationSystem", "EngineSettings" });
		// The effects of the abilities (official engine plugin, no network).
		PrivateDependencyModuleNames.Add("Niagara");
		// Reading Data/*.json in the tests that compare the maps with it (official module, no network).
		PrivateDependencyModuleNames.Add("Json");
	}
}

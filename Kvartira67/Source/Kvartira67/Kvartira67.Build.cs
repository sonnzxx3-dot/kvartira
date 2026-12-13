using UnrealBuildTool;

public class Kvartira67 : ModuleRules
{
	public Kvartira67(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new[]
		{
			"Core", "CoreUObject", "Engine", "InputCore",
			"EnhancedInput", "UMG", "Slate", "SlateCore",
			"AIModule", "NavigationSystem", "GameplayTasks",
			"Niagara", "MetasoundEngine", "AudioMixer",
			"GeometryScriptingCore", "ModelingOperators"
		});

		PrivateDependencyModuleNames.AddRange(new[]
		{
			"RenderCore", "RHI", "Projects", "DeveloperSettings"
		});
	}
}

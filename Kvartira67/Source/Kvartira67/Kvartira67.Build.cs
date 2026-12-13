using UnrealBuildTool;

public class Kvartira67 : ModuleRules
{
	public Kvartira67(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Только то, что действительно включается кодом. Лишние модули — это лишние
		// зависимости сборки и риск, что проект не откроется на чужой машине.
		PublicDependencyModuleNames.AddRange(new[]
		{
			"Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput"
		});

		// UDeveloperSettings (настройки проекта в Project Settings) живёт в DeveloperSettings.
		PrivateDependencyModuleNames.AddRange(new[]
		{
			"DeveloperSettings"
		});
	}
}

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
			"Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput",

			// UDeveloperSettings наследуют UKvInputConfig и UKvApartmentSettings,
			// а их заголовки — ПУБЛИЧНЫЕ. Значит модуль обязан быть публичным:
			// с Private он даёт ошибку сборки в любом модуле, который их включит.
			"DeveloperSettings"
		});
	}
}

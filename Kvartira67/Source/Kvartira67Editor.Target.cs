using UnrealBuildTool;
using System.Collections.Generic;

public class Kvartira67EditorTarget : TargetRules
{
	public Kvartira67EditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		// UE 5.8 требует минимум V7: при V6 редактор выдаёт «Target Upgrade Required»
		// и модуль не собирается. V7 включает актуальные дефолты сборки (C++20 и др.).
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.Add("Kvartira67");
	}
}

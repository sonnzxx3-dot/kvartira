using UnrealBuildTool;
using System.Collections.Generic;

public class Kvartira67EditorTarget : TargetRules
{
	public Kvartira67EditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V6;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("Kvartira67");
	}
}

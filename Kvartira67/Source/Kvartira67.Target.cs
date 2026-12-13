using UnrealBuildTool;
using System.Collections.Generic;

public class Kvartira67Target : TargetRules
{
	public Kvartira67Target(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V6;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("Kvartira67");
	}
}

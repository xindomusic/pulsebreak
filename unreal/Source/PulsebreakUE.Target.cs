using UnrealBuildTool;
using System.Collections.Generic;

public class PulsebreakUETarget : TargetRules
{
	public PulsebreakUETarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		ExtraModuleNames.AddRange(new string[] { "PulsebreakUE" });
	}
}

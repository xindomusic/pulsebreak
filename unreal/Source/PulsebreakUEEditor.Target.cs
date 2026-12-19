using UnrealBuildTool;
using System.Collections.Generic;

public class PulsebreakUEEditorTarget : TargetRules
{
	public PulsebreakUEEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		ExtraModuleNames.AddRange(new string[] { "PulsebreakUE" });
	}
}

using UnrealBuildTool;

public class PulsebreakUE : ModuleRules
{
	public PulsebreakUE(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "InputCore", "UMG", "Slate", "SlateCore", "AssetRegistry", "AudioMixer", "ProceduralMeshComponent"
		});
	}
}

using UnrealBuildTool;

public class Uplink : ModuleRules
{
	public Uplink(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine" });
		PrivateDependencyModuleNames.AddRange(new string[] { "Projects", "ApplicationCore", "AudioCaptureCore", "UplinkLibrary" });
	}
}

using UnrealBuildTool;
public class WaterPolo : ModuleRules
{
    public WaterPolo(ReadOnlyTargetRules target) : base(target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "ProceduralMeshComponent", "SlateCore" });
        PublicSystemLibraries.Add("Xinput.lib");
        PrivateDependencyModuleNames.AddRange(new[] { "MediaAssets", "AudioMixer" });
    }
}

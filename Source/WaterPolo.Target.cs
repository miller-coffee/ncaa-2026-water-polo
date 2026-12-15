using UnrealBuildTool;
public class WaterPoloTarget : TargetRules
{
    public WaterPoloTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("WaterPolo");
    }
}

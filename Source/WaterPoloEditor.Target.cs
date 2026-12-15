using UnrealBuildTool;
public class WaterPoloEditorTarget : TargetRules
{
    public WaterPoloEditorTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("WaterPolo");
    }
}

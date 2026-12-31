using UnrealBuildTool;

public class SRProbeTarget : TargetRules
{
    public SRProbeTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("SRProbe");
    }
}

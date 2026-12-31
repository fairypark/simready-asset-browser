using UnrealBuildTool;

// BuildCookRun enumerates the Editor target even when using the installed editor.
public class SRProbeEditorTarget : TargetRules
{
    public SRProbeEditorTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
    }
}

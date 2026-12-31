using UnrealBuildTool;

public class SRBrowserCheck : ModuleRules
{
    public SRBrowserCheck(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[] {"Core", "CoreUObject", "Engine",
            "Slate", "SlateCore", "UnrealEd", "InputCore", "LevelEditor", "AssetRegistry",
            "ToolMenus", "Projects"});
    }
}

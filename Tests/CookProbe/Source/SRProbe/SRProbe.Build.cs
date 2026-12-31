using UnrealBuildTool;

// Only the disposable test game contains this module.
public class SRProbe : ModuleRules
{
    public SRProbe(ReadOnlyTargetRules target) : base(target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "PhysicsCore", "Projects", "RHI" });
    }
}

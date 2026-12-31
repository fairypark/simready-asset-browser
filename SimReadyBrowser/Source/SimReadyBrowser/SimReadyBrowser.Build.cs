using UnrealBuildTool;

public class SimReadyBrowser : ModuleRules
{
    public SimReadyBrowser(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicSystemLibraries.Add("bcrypt.lib"); // Win64 system SHA-256 for offline receipt checks
        PrivateDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "InputCore", "Json", "Projects",
            "Slate", "SlateCore", "UnrealEd", "ToolMenus", "PythonScriptPlugin", "ImageCore",
            "AssetRegistry", "PhysicsCore", "ContentBrowser", "ApplicationCore", "TypedElementFramework"
        });
    }
}

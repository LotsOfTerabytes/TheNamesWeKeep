using UnrealBuildTool;

public class TNWKEditor : ModuleRules
{
    public TNWKEditor(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[]
        {
            "AssetRegistry",
            "BlueprintGraph",
            "Core",
            "CoreUObject",
            "Engine",
            "UnrealEd"
        });
    }
}

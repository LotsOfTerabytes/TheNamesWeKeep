using UnrealBuildTool;

public class TNWKAnimation : ModuleRules
{
    public TNWKAnimation(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        // Public headers expose the interactable data contract (data assets, components,
        // a world subsystem and developer settings), so consumers need these engine modules.
        PublicDependencyModuleNames.AddRange(new[]
        {
            "Core",
            "CoreUObject",
            "DeveloperSettings",
            "Engine"
        });

        PrivateDependencyModuleNames.AddRange(new[]
        {
            "TNWKCore"
        });
    }
}

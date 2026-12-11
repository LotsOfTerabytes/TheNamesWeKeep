using UnrealBuildTool;

public class TNWKWorld : ModuleRules
{
    public TNWKWorld(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "GameplayTags"
        });
        PrivateDependencyModuleNames.AddRange(new[]
        {
            "Json",
            "TNWKCore"
        });
    }
}

using UnrealBuildTool;

public class TNWKMissions : ModuleRules
{
    public TNWKMissions(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "TNWKCore"
        });
        PrivateDependencyModuleNames.AddRange(new[]
        {
            "TNWKStory"
        });
    }
}

using UnrealBuildTool;

public class TNWKGame : ModuleRules
{
    public TNWKGame(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "InputCore",
            "TNWKCore",
            "TNWKPlatform",
            "TNWKStory",
            "TNWKWorld"
        });
    }
}

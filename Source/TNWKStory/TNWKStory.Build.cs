using UnrealBuildTool;

public class TNWKStory : ModuleRules
{
    public TNWKStory(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[]
        {
            "Core"
        });
    }
}

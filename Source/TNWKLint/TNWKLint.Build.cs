using UnrealBuildTool;

public class TNWKLint : ModuleRules
{
    public TNWKLint(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[]
        {
            "Core"
        });
    }
}

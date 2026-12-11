using UnrealBuildTool;

public class TNWKTests : ModuleRules
{
    public TNWKTests(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "TNWKPlatform"
        });
    }
}

using UnrealBuildTool;

public class TNWKRender : ModuleRules
{
    public TNWKRender(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "DeveloperSettings"
        });
        PrivateDependencyModuleNames.AddRange(new[]
        {
            "ImageCore",
            "TNWKCore",
            "TNWKPlatform"
        });
    }
}

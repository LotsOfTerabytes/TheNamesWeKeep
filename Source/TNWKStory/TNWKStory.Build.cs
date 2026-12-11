using UnrealBuildTool;

public class TNWKStory : ModuleRules
{
    public TNWKStory(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[]
        {
            "Core",
            "CoreUObject",
            "Engine"
        });
        PrivateDependencyModuleNames.AddRange(new[]
        {
            "Json",
            "Slate",
            "SlateCore"
        });
    }
}

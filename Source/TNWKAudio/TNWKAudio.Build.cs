using UnrealBuildTool;

public class TNWKAudio : ModuleRules
{
    public TNWKAudio(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[]
        {
            "Core"
        });
    }
}

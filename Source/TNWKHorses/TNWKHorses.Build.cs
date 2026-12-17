using UnrealBuildTool;

public class TNWKHorses : ModuleRules
{
    public TNWKHorses(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "Json",
            "TNWKCore"
        });
    }
}

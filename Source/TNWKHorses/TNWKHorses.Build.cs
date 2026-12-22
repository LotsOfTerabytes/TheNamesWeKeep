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
        // Behaviour/: a whistled horse follows the navmesh where a map has one (US-HOR-02).
        PrivateDependencyModuleNames.Add("NavigationSystem");
    }
}

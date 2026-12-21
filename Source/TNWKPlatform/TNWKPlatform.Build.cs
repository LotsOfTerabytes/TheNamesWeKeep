using UnrealBuildTool;

public class TNWKPlatform : ModuleRules
{
    public TNWKPlatform(ReadOnlyTargetRules Target) : base(Target)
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
            "RHI"
        });

        if (Target.Platform == UnrealTargetPlatform.Win64)
        {
            PrivateDependencyModuleNames.Add("D3D12RHI");
        }
    }
}

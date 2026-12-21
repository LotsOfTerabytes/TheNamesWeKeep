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
            PrivateDependencyModuleNames.AddRange(new[] {"D3D12RHI", "ApplicationCore", "Slate", "SlateCore"});
            PublicSystemLibraries.Add("User32.lib");
            if (Target.Configuration == UnrealTargetConfiguration.Development)
            {
                PrivateDependencyModuleNames.Add("RenderCore");
            }
        }
    }
}

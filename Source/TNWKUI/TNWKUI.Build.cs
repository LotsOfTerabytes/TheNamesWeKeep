using UnrealBuildTool;

public class TNWKUI : ModuleRules
{
    public TNWKUI(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "Slate",
            "SlateCore",
            "TNWKCore"
        });
        PrivateDependencyModuleNames.AddRange(new[]
        {
            "InputCore",
            "RenderCore",
            "RHI",
            "TNWKAudio",
            "TNWKPlatform"
        });
    }
}

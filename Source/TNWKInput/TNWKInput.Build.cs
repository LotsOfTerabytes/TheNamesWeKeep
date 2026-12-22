using UnrealBuildTool;

public class TNWKInput : ModuleRules
{
    public TNWKInput(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        // TNWKGame adapts this module to its player controller; this module never depends on the game.
        PublicDependencyModuleNames.AddRange(new[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "InputCore",
            "TNWKPlatform"
        });
        PrivateDependencyModuleNames.AddRange(new[]
        {
            "EnhancedInput",
            "Slate",
            "SlateCore",
            "TNWKCore"
        });
    }
}

using UnrealBuildTool;

public class TNWKAI : ModuleRules
{
    public TNWKAI(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        // Public headers expose data assets, a world subsystem and actor components (US-AI-01).
        PublicDependencyModuleNames.AddRange(new[]
        {
            "Core",
            "CoreUObject",
            "Engine"
        });

        // AIModule is an engine module (no plugin): residents walk through AAIController::MoveToLocation.
        // TNWKStory (IStoryState) and TNWKRender (the Atmosphere Director's clock) are read only through
        // private adapters, so TNWKAI's public headers never expose their types.
        PrivateDependencyModuleNames.AddRange(new[]
        {
            "AIModule",
            "TNWKCore",
            "TNWKRender",
            "TNWKStory"
        });
    }
}

using UnrealBuildTool;

public class TNWKCinematics : ModuleRules
{
    public TNWKCinematics(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        // Public headers expose the Scene API: a world subsystem, a primary data asset and reflected structs.
        PublicDependencyModuleNames.AddRange(new[]
        {
            "Core",
            "CoreUObject",
            "Engine"
        });

        // Sequencer stays private (only the Sequencer adaptor uses it). TNWKStory (IStoryState) and TNWKUI
        // (Cover API) are read through private adapters so neither leaks into the Scene API headers.
        PrivateDependencyModuleNames.AddRange(new[]
        {
            "LevelSequence",
            "MovieScene",
            "TNWKCore",
            "TNWKStory",
            "TNWKUI"
        });
    }
}

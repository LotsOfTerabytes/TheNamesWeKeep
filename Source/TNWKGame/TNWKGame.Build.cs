using UnrealBuildTool;

public class TNWKGame : ModuleRules
{
    public TNWKGame(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        // TNWKAnimation and TNWKHorses: the player is ITNWKInteractor and ITNWKHorseRider (Player/). TNWKAudio, TNWKCinematics,
        // TNWKRender, TNWKStory, TNWKUI and TNWKWorld: the proof-of-concept adapters in Wiring/ live here, so
        // none of those modules depends on another. TNWKInput: the player controller reads it through Wiring/ too.
        PrivateDependencyModuleNames.AddRange(new[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "InputCore",
            "EnhancedInput",
            "AudioExtensions",
            "ImageCore",
            "Json",
            "ProceduralMeshComponent",
            "TNWKCore",
            "TNWKPlatform",
            "TNWKAI",
            "TNWKAnimation",
            "TNWKAudio",
            "TNWKCinematics",
            "TNWKHorses",
            "TNWKInput",
            "TNWKMissions", "Slate", "SlateCore",
            "TNWKRender",
            "TNWKStory",
            "TNWKUI",
            "TNWKWorld"
        });
    }
}

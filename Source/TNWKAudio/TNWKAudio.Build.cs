using UnrealBuildTool;

public class TNWKAudio : ModuleRules
{
    public TNWKAudio(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        // US-AUD-03: the conversation director's public headers expose UObject types, a world subsystem and
        // engine sound types, so these engine modules are public. Middleware stays behind ITNWKVoiceBackend.
        PublicDependencyModuleNames.AddRange(new[]
        {
            "Core",
            "CoreUObject",
            "Engine"
        });
    }
}

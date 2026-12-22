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
        // US-AUD-02: the reference line loader reads Saved/Dialogue/lines.json.
        // US-AUD-03: TNWKCore for the shared STATGROUP_TNWK (CodingStandard: modules may depend on TNWKCore).
        PrivateDependencyModuleNames.AddRange(new[]
        {
            "AudioExtensions",
            "Json",
            "TNWKCore"
        });

        // Until US-AUD-02 has a cooked line database, development packages carry the reference one that
        // tools/import-screenplay.js writes. A wildcard, so a checkout without the file still builds.
        if (Target.Configuration != UnrealTargetConfiguration.Shipping)
        {
            RuntimeDependencies.Add("$(ProjectDir)/Saved/Dialogue/...", StagedFileType.UFS);
        }
    }
}

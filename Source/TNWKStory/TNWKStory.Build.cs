using UnrealBuildTool;

public class TNWKStory : ModuleRules
{
    public TNWKStory(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "Json"
        });
        PrivateDependencyModuleNames.AddRange(new[]
        {
            "Slate",
            "SlateCore"
        });
        // The story core reads the authored JSON at start, so packaged builds carry it (StoryContentLoader).
        RuntimeDependencies.Add("$(ProjectDir)/world-state/data/...", StagedFileType.UFS);
        // TNWK.Story.State.SnapshotParity compares against the Node build's answers. The Shipping audit rejects them.
        if (Target.Configuration != UnrealTargetConfiguration.Shipping)
        {
            RuntimeDependencies.Add("$(ProjectDir)/world-state/exports/...", StagedFileType.UFS);
        }
    }
}

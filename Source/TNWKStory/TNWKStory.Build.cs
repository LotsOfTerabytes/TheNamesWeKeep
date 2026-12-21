using UnrealBuildTool;

public class TNWKStory : ModuleRules
{
    public TNWKStory(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine" });
        PrivateDependencyModuleNames.Add("Json");
        if (Target.Configuration != UnrealTargetConfiguration.Shipping)
        {
            PrivateDependencyModuleNames.AddRange(new[] { "Slate", "SlateCore" });
            // Keep the Development snapshot in the cooked UFS container so a cold
            // packaged launch does not pay Defender/file-open latency on a loose
            // multi-megabyte JSON file. The read path remains ProjectDir-relative;
            // the platform file layer resolves it through the mounted pak.
            RuntimeDependencies.Add("$(ProjectDir)/world-state/exports/beat-snapshots.json", StagedFileType.UFS);
        }
    }
}

using UnrealBuildTool;

public class TNWKEditor : ModuleRules
{
    public TNWKEditor(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[]
        {
            "AssetRegistry",
            "AudioEditor",
            "BlueprintGraph",
            "Core",
            "CoreUObject",
            "Engine",
            "UnrealEd",
            // ProofMap/: the grey-box proof map commandlet (Data Layers, the golden fixture, the span-layer catalogue).
            "DataLayerEditor",
            "GameplayTags",
            "Json",
            "TNWKWorld"
        });
    }
}

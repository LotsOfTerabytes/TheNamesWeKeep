using UnrealBuildTool;

public class TNWKDataImport : ModuleRules
{
    public TNWKDataImport(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[]
        {
            "Core"
        });
    }
}

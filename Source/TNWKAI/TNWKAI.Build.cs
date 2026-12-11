using UnrealBuildTool;

public class TNWKAI : ModuleRules
{
    public TNWKAI(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[]
        {
            "Core"
        });
    }
}

using UnrealBuildTool;

[SupportedPlatforms("Win64")]
public class TheNamesWeKeepTarget : TargetRules
{
    public TheNamesWeKeepTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V7;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
        WindowsPlatform.Compiler = WindowsCompiler.VisualStudio2022;
        WindowsPlatform.WindowsSdkVersion = "10.0.26100.0";
        ExtraModuleNames.Add("TNWKGame");
    }
}

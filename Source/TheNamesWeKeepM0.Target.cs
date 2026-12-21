using UnrealBuildTool;

[SupportedPlatforms("Win64")]
public class TheNamesWeKeepM0Target : TargetRules
{
    public TheNamesWeKeepM0Target(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V7;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
        WindowsPlatform.Compiler = WindowsCompiler.VisualStudio2022;
        WindowsPlatform.bUseBundledDbgHelp = true;
        WindowsPlatform.WindowsSdkVersion = "10.0.26100.0";
        ExtraModuleNames.Add("TNWKM0Game");
    }
}

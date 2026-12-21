using UnrealBuildTool;

[SupportedPlatforms("Win64")]
public class TheNamesWeKeepM0EditorTarget : TargetRules
{
    public TheNamesWeKeepM0EditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V7;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
        WindowsPlatform.Compiler = WindowsCompiler.VisualStudio2022;
        WindowsPlatform.bUseBundledDbgHelp = true;
        WindowsPlatform.WindowsSdkVersion = "10.0.26100.0";
        ExtraModuleNames.Add("TNWKM0Game");
    }
}

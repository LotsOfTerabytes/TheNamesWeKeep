using UnrealBuildTool;

[SupportedPlatforms("Win64")]
public class TheNamesWeKeepEditorTarget : TargetRules
{
    public TheNamesWeKeepEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V7;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
        WindowsPlatform.Compiler = WindowsCompiler.VisualStudio2022;
        WindowsPlatform.WindowsSdkVersion = "10.0.26100.0";
        ExtraModuleNames.Add("TNWKGame");
    }
}

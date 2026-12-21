#include "TNWKGameUserSettings.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "Misc/ConfigCacheIni.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTNWKSettingsMigrationTest,
    "TNWK.Platform.SettingsMigration",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTNWKSettingsMigrationTest::RunTest(const FString& Parameters)
{
    const TCHAR* Section = TEXT("TNWK.PresetSettings");
    FConfigFile VersionOne;
    VersionOne.SetString(Section, TEXT("Version"), TEXT("1"));
    VersionOne.SetString(Section, TEXT("ChosenPreset"), TEXT("0"));
    VersionOne.SetString(Section, TEXT("PlayerChosePreset"), TEXT("True"));

    const FTNWKPresetPreferences Migrated = FTNWKPresetPreferences::Read(VersionOne);
    TestTrue(TEXT("Version-one choice remains selected"), Migrated.bPlayerChosePreset && Migrated.ChosenPreset == ETNWKPreset::Lowest);
    TestTrue(TEXT("Migrated settings require fresh adapter identity"), Migrated.NeedsBenchmark(TEXT("iris-xe/7077")));

    FConfigFile Truncated;
    Truncated.SetString(Section, TEXT("Version"), TEXT("2"));
    Truncated.SetString(Section, TEXT("ChosenPreset"), TEXT("bad"));
    const FTNWKPresetPreferences Default = FTNWKPresetPreferences::Read(Truncated);
    TestTrue(TEXT("Truncated settings restore safe defaults"), !Default.bPlayerChosePreset && Default.ChosenPreset == ETNWKPreset::Laptop);
    TestTrue(TEXT("Truncated settings require benchmark"), Default.NeedsBenchmark(TEXT("iris-xe/7077")));

    FTNWKPresetPreferences Saved = Migrated;
    Saved.HardwareKey = TEXT("iris-xe/7077");
    Saved.RecommendedPreset = ETNWKPreset::Laptop;
    Saved.RecommendedUpscaler = ETNWKUpscaler::XeSS;
    FConfigFile Current;
    Saved.Write(Current);
    const FTNWKPresetPreferences Reloaded = FTNWKPresetPreferences::Read(Current);
    TestTrue(TEXT("Choice is distinct from recommendation after reopening"),
        Reloaded.bPlayerChosePreset && Reloaded.ChosenPreset == ETNWKPreset::Lowest &&
        Reloaded.RecommendedPreset == ETNWKPreset::Laptop);
    TestTrue(TEXT("Recommended upscaler survives reopening"), Reloaded.RecommendedUpscaler == ETNWKUpscaler::XeSS);
    TestFalse(TEXT("Unchanged GPU skips benchmark"), Reloaded.NeedsBenchmark(TEXT("iris-xe/7077")));
    TestTrue(TEXT("Different GPU reruns benchmark"), Reloaded.NeedsBenchmark(TEXT("arc/8509")));
    TestTrue(TEXT("Changed driver reruns benchmark"), Reloaded.NeedsBenchmark(TEXT("iris-xe/8509")));
    const FString Path = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Automation"),
        FGuid::NewGuid().ToString(EGuidFormats::Digits) + TEXT("-GameUserSettings.ini"));
    Current.SetString(TEXT("EngineFixture"), TEXT("ExistingSetting"), TEXT("PreserveMe"));
    if (TestTrue(TEXT("Atomic write creates settings"), UTNWKGameUserSettings::WritePresetFile(Current, Path)))
    {
        FConfigFile OnDisk;
        OnDisk.Read(Path);
        const FTNWKPresetPreferences Loaded = FTNWKPresetPreferences::Read(OnDisk);
        TestTrue(TEXT("Read after restart sees the saved choice and adapter"),
            Loaded.bPlayerChosePreset && Loaded.ChosenPreset == ETNWKPreset::Lowest &&
            !Loaded.NeedsBenchmark(TEXT("iris-xe/7077")));

        Saved.HardwareKey = TEXT("iris-xe/8509");
        Saved.Write(OnDisk);
        TestTrue(TEXT("Atomic update replaces existing settings"), UTNWKGameUserSettings::WritePresetFile(OnDisk, Path));
        FConfigFile Replaced;
        Replaced.Read(Path);
        FString EngineValue;
        TestTrue(TEXT("An unrelated config section survives replacement"),
            Replaced.GetString(TEXT("EngineFixture"), TEXT("ExistingSetting"), EngineValue) && EngineValue == TEXT("PreserveMe"));
        TestFalse(TEXT("The replaced file contains the new adapter key"),
            FTNWKPresetPreferences::Read(Replaced).NeedsBenchmark(TEXT("iris-xe/8509")));
    }
    IFileManager::Get().Delete(*Path, false, false, true);
    return true;
}
#endif

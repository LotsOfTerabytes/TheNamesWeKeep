#include "TNWKPresetPicker.h"
#include "TNWKPresetDefinition.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTNWKPresetPickerTest,
    "TNWK.Platform.PresetPicker",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTNWKPresetPickerTest::RunTest(const FString& Parameters)
{
    constexpr uint64 GiB = 1024ull * 1024ull * 1024ull;
    const FTNWKPresetPickerTuning Tuning;
    const FTNWKBenchmarkHardware Laptop{0x8086, 128 * 1024 * 1024, 16 * GiB, 32 * GiB, true, false};
    const FTNWKBenchmarkHardware Gen11{0x8086, 128 * 1024 * 1024, 8 * GiB, 16 * GiB, false, false};
    const FTNWKBenchmarkHardware Discrete{0x10de, 8 * GiB, 8 * GiB, 16 * GiB, true, true};
    const FTNWKBenchmarkResult LaptopPass{{19.0, 22.0, 22.0, 25.0}};
    const FTNWKBenchmarkResult WeakPass{{19.0 * 1.3, 22.0 * 1.3, 22.0 * 1.3, 25.0 * 1.3}};
    const FTNWKBenchmarkResult HighPass{{10.0, 10.0, 11.0}};
    const auto Verify = [this, &Tuning](
        const TCHAR* Label, const FTNWKBenchmarkHardware& Hardware, const FTNWKBenchmarkResult& Pass,
        const FTNWKBenchmarkResult* High, ETNWKPreset Preset, ETNWKUpscaler Upscaler)
    {
        const FTNWKPresetPick Pick = FTNWKPresetPicker::Choose(Hardware, Pass, High, Tuning);
        TestTrue(FString::Printf(TEXT("%s preset"), Label), Pick.Preset == Preset);
        TestTrue(FString::Printf(TEXT("%s upscaler preference"), Label), Pick.PreferredUpscaler == Upscaler);
    };
    Verify(TEXT("Reference laptop"), Laptop, LaptopPass, nullptr, ETNWKPreset::Laptop, ETNWKUpscaler::XeSS);
    Verify(TEXT("Provisional weaker Iris Xe"), Laptop, WeakPass, nullptr, ETNWKPreset::Lowest, ETNWKUpscaler::XeSS);
    Verify(TEXT("Gen11 without DP4a"), Gen11, WeakPass, nullptr, ETNWKPreset::Lowest, ETNWKUpscaler::TSR);
    Verify(TEXT("8 GiB discrete GPU"), Discrete, LaptopPass, &HighPass, ETNWKPreset::High, ETNWKUpscaler::XeSS);
    Verify(TEXT("High unavailable on SM5"), Laptop, LaptopPass, &HighPass, ETNWKPreset::Laptop, ETNWKUpscaler::XeSS);

    FTNWKPresetPickerTuning Exact = Tuning;
    Exact.ThermalDerate = 1.0;
    const FTNWKBenchmarkResult LaptopLimit{{28.3, 28.3, 33.3}};
    const FTNWKBenchmarkResult HighLimit{{14.2}};
    const FTNWKBenchmarkResult LaptopTail{{28.3, 28.3, 33.31}};
    const FTNWKBenchmarkResult HighOver{{14.21}};
    const FTNWKBenchmarkResult Invalid{{22.0, 0.0}};

    TestTrue(TEXT("Exact Laptop boundaries accepted"),
        FTNWKPresetPicker::Choose(Laptop, LaptopLimit, nullptr, Exact).Preset == ETNWKPreset::Laptop);
    TestTrue(TEXT("Laptop tail over budget rejected"),
        FTNWKPresetPicker::Choose(Laptop, LaptopTail, nullptr, Exact).Preset == ETNWKPreset::Lowest);
    TestTrue(TEXT("Exact High boundary accepted"),
        FTNWKPresetPicker::Choose(Discrete, LaptopPass, &HighLimit, Exact).Preset == ETNWKPreset::High);
    TestTrue(TEXT("High above limit yields Laptop"),
        FTNWKPresetPicker::Choose(Discrete, LaptopPass, &HighOver, Exact).Preset == ETNWKPreset::Laptop);
    TestTrue(TEXT("Invalid GPU samples yield Lowest"),
        FTNWKPresetPicker::Choose(Discrete, Invalid, &HighLimit, Exact).Preset == ETNWKPreset::Lowest);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTNWKPresetLookGuardTest,
    "TNWK.Platform.PresetLookGuard",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTNWKPresetLookGuardTest::RunTest(const FString& Parameters)
{
    TestTrue(TEXT("Exposure rejected"), UTNWKPresetDefinition::IsProtectedConsoleVariable(TEXT("r.EyeAdaptationQuality")));
    TestTrue(TEXT("Tone curve rejected"), UTNWKPresetDefinition::IsProtectedConsoleVariable(TEXT("r.Tonemapper.Quality")));
    TestTrue(TEXT("Indirect scalability override rejected"), UTNWKPresetDefinition::IsProtectedConsoleVariable(TEXT("sg.GlobalIlluminationQuality")));
    TestTrue(TEXT("Sky colours rejected case-insensitively"), UTNWKPresetDefinition::IsProtectedConsoleVariable(TEXT("R.SkyLightIntensityMultiplier")));
    TestTrue(TEXT("Fog colour rejected"), UTNWKPresetDefinition::IsProtectedConsoleVariable(TEXT("r.FogColor")));
    TestTrue(TEXT("Colour grading LUT rejected"), UTNWKPresetDefinition::IsProtectedConsoleVariable(TEXT("r.ColorGradingLUT")));
    TestTrue(TEXT("Named LUT override rejected"), UTNWKPresetDefinition::IsProtectedConsoleVariable(TEXT("r.PostProcess.LUT.Source")));
    TestTrue(TEXT("Pacing owner cannot be bypassed"), UTNWKPresetDefinition::IsProtectedConsoleVariable(TEXT("r.VSync")));
    TestTrue(TEXT("Screen resolution bypass rejected"), UTNWKPresetDefinition::IsProtectedConsoleVariable(TEXT("r.ScreenPercentage")));
    TestFalse(TEXT("Shadow resolution permitted through owning allow-list"), UTNWKPresetDefinition::IsProtectedConsoleVariable(TEXT("r.Shadow.MaxResolution")));
    return true;
}
#endif

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Opening/TNWKOpeningSynth.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKOpeningSynthTest, "TNWK.Game.OpeningSynth", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FTNWKOpeningSynthTest::RunTest(const FString& Parameters)
{
    constexpr int32 Rate = FTNWKOpeningSynth::Rate;
    const auto Measure = [](const TArray<int16>& Frames, int32 From, int32 To, float& Peak, float& Rms)
    {
        double Sum = 0.0;
        Peak = 0.0f;
        for (int32 Index = From * 2; Index < To * 2; ++Index)
        {
            const float Value = Frames[Index] / 32768.0f;
            Peak = FMath::Max(Peak, FMath::Abs(Value));
            Sum += Value * Value;
        }
        Rms = static_cast<float>(FMath::Sqrt(Sum / FMath::Max(1, (To - From) * 2)));
    };

    // Silence really is silence.
    FTNWKOpeningSynth Quiet;
    TArray<int16> Frames;
    Frames.SetNumZeroed(Rate * 2);
    Quiet.SetBeds(0.42f, 0.5f, 0.0f, 0.0f);
    Quiet.Play(ETNWKSynthSound::Hoof, 1.0f);
    Quiet.Render(Frames.GetData(), Rate);
    float Peak = 0.0f, Rms = 0.0f;
    Measure(Frames, 0, Rate, Peak, Rms);
    TestEqual(TEXT("Volume 0 is silent"), Peak, 0.0f);

    // Outdoors at the default volume: the wind sits well under a footstep, and nothing clips.
    FTNWKOpeningSynth Synth;
    Synth.SetBeds(0.42f, 0.0f, 0.0f, 0.576f);
    Frames.SetNumZeroed(Rate * 2 * 8);
    Synth.Render(Frames.GetData(), Rate * 8);
    float WindPeak = 0.0f, WindRms = 0.0f;
    Measure(Frames, Rate * 3, Rate * 8, WindPeak, WindRms);
    AddInfo(FString::Printf(TEXT("wind peak %.3f rms %.4f"), WindPeak, WindRms));
    TestTrue(TEXT("The wind can be heard but stays a background"), WindRms > 0.002f && WindRms < 0.05f);

    static const TCHAR* Names[] = { TEXT("step dirt"), TEXT("step wood"), TEXT("hoof"), TEXT("knock"), TEXT("scrape"), TEXT("pour"), TEXT("paper"), TEXT("bell"), TEXT("whistle"), TEXT("shot"), TEXT("click") };
    static_assert(UE_ARRAY_COUNT(Names) == static_cast<int32>(ETNWKSynthSound::Count));
    Synth.SetBeds(0.0f, 0.0f, 0.0f, 0.576f);
    TArray<int16> Rest;
    Rest.SetNumZeroed(Rate * 2 * 6);
    Synth.Render(Rest.GetData(), Rate * 6);
    for (int32 Index = 0; Index < static_cast<int32>(ETNWKSynthSound::Count); ++Index)
    {
        TArray<int16> One;
        One.SetNumZeroed(Rate * 2 * 2);
        Synth.Play(static_cast<ETNWKSynthSound>(Index), 0.35f, 0.0f);
        Synth.Render(One.GetData(), Rate * 2);
        Measure(One, 0, Rate / 5, Peak, Rms);
        float Mean = 0.0f;
        for (const float Value : Synth.GetBuffer(static_cast<ETNWKSynthSound>(Index))) { Mean += Value; }
        Mean /= Synth.GetBuffer(static_cast<ETNWKSynthSound>(Index)).Num();
        float TailPeak = 0.0f, TailRms = 0.0f;
        Measure(One, Rate * 3 / 2, Rate * 2, TailPeak, TailRms);
        AddInfo(FString::Printf(TEXT("%s peak %.3f rms %.4f mean %.4f tail %.4f"), Names[Index], Peak, Rms, Mean, TailPeak));
        TestTrue(FString::Printf(TEXT("%s can be heard and does not clip"), Names[Index]), Peak > 0.02f && Peak < 0.6f);
        TestTrue(FString::Printf(TEXT("%s ends"), Names[Index]), TailPeak < 0.01f);
        TestTrue(FString::Printf(TEXT("%s has no offset"), Names[Index]), FMath::Abs(Mean) < 0.03f);
    }

    // The night: a fire close by, and crickets well behind it.
    Synth.SetBeds(0.0f, 0.0f, 0.0f, 0.576f);
    Synth.SetNight(0.55f, 0.0f, 0.0f);
    Synth.Render(Frames.GetData(), Rate * 8);
    Measure(Frames, Rate * 4, Rate * 8, Peak, Rms);
    AddInfo(FString::Printf(TEXT("fire peak %.3f rms %.4f"), Peak, Rms));
    TestTrue(TEXT("The fire can be heard and does not clip"), Rms > 0.002f && Peak < 0.5f);
    Synth.SetNight(0.0f, 0.0f, 1.0f);
    Synth.Render(Frames.GetData(), Rate * 8);
    Measure(Frames, Rate * 4, Rate * 8, Peak, Rms);
    AddInfo(FString::Printf(TEXT("crickets peak %.4f rms %.4f"), Peak, Rms));
    TestTrue(TEXT("Crickets stay faint"), Peak > 0.003f && Peak < 0.03f);

    // Two dozen loud things at once: rounded off, never past full scale.
    for (int32 Index = 0; Index < 40; ++Index) { Synth.Play(ETNWKSynthSound::Hoof, 1.0f, Index % 2 ? 1.0f : -1.0f); }
    Synth.SetBeds(1.0f, 1.0f, 1.0f, 1.0f);
    Synth.Render(Frames.GetData(), Rate * 8);
    Measure(Frames, 0, Rate * 8, Peak, Rms);
    TestTrue(TEXT("A crowd of sounds never clips"), Peak <= 0.92f);
    return true;
}

#endif

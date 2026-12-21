#include "Streaming/TNWKStreamingPrediction.h"
#include "Streaming/TNWKStreamingSettings.h"
#include "TNWKPlatformTypes.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTNWKStreamingPredictionTest,
    "TNWK.World.PredictiveSource",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTNWKStreamingPredictionTest::RunTest(const FString& Parameters)
{
    FTNWKStreamingPrediction Prediction;
    Prediction.Advance(FVector(1000.0, 0.0, 0.0), 1.0 / 60.0);
    TestFalse(TEXT("10 m/s alone does not enable the source"), Prediction.bActive);

    Prediction.Advance(FVector(1200.0, 0.0, 0.0), 1.0 / 60.0);
    TestTrue(TEXT("Above 10 m/s enables the source"), Prediction.bActive);
    for (int32 Frame = 0; Frame < 29; ++Frame)
    {
        Prediction.Advance(FVector(1200.0, 0.0, 0.0), 1.0 / 60.0);
    }
    TestTrue(TEXT("Lead reaches 24 m within 1 m by 0.5 s"),
        Prediction.LeadOffset().Equals(FVector(2400.0, 0.0, 0.0), 100.0));

    Prediction.Advance(FVector(900.0, 0.0, 0.0), 1.0 / 60.0);
    TestTrue(TEXT("At 9 m/s the active source is retained"), Prediction.bActive);
    Prediction.Advance(FVector(899.0, 0.0, 0.0), 1.0 / 60.0);
    TestFalse(TEXT("Below 9 m/s removes the source"), Prediction.bActive);

    FTNWKStreamingPrediction Turning;
    Turning.Advance(FVector(1200.0, 0.0, 0.0), 0.5);
    Turning.Advance(FVector(0.0, 1200.0, 0.0), 1.0 / 60.0);
    TestTrue(TEXT("Lead follows the smoothed turn"), Turning.LeadOffset().X > 0.0 && Turning.LeadOffset().Y > 0.0);

    const float GridRange = UTNWKStreamingSettings::MainGridRangeMeters;
    TestEqual(TEXT("Lowest range in meters"), GridRange * UTNWKStreamingSettings::DefaultRangeScale(ETNWKPreset::Lowest), 256.f);
    TestEqual(TEXT("Laptop range in meters"), GridRange * UTNWKStreamingSettings::DefaultRangeScale(ETNWKPreset::Laptop), 384.f);
    TestEqual(TEXT("High range in meters"), GridRange * UTNWKStreamingSettings::DefaultRangeScale(ETNWKPreset::High), 512.f);
    return true;
}
#endif

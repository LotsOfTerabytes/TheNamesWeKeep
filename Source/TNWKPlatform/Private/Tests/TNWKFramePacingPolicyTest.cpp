#include "TNWKFramePacingPolicy.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTNWKFramePacingPolicyTest,
    "TNWK.Platform.Pacing.SyncInterval",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTNWKFramePacingPolicyTest::RunTest(const FString& Parameters)
{
    const auto Verify = [this](FTNWKDisplayRefreshRate Rate, int32 Target, int32 ExpectedInterval)
    {
        const FString Case = FString::Printf(TEXT("%u/%u Hz at %d fps"), Rate.Numerator, Rate.Denominator, Target);
        const FTNWKFramePacingDecision Decision = FTNWKFramePacingPolicy::Choose(Rate, Target);
        TestEqual(Case + TEXT(" retains the active cap"), Decision.TargetFramesPerSecond, Target);
        TestEqual(Case + TEXT(" chooses the expected sync interval"), Decision.PresentInterval, ExpectedInterval);
        TestTrue(Case + TEXT(" uses the expected pacing method"),
            Decision.Method == (ExpectedInterval > 0 ? ETNWKFramePacingMethod::DisplaySync :
                ETNWKFramePacingMethod::FrameTimeLimiter));
        TestTrue(Case + TEXT(" uses precisely 1 divided by target FPS"), Decision.FrameIntervalSeconds == 1.0 / Target);
    };

    const FTNWKDisplayRefreshRate Family60[] = {{60, 1}, {60000, 1001}, {5994, 100}, {13870000, 231088}, {6006, 100}};
    for (const FTNWKDisplayRefreshRate Rate : Family60)
    {
        Verify(Rate, 30, 2);
        Verify(Rate, 60, 1);
    }
    const FTNWKDisplayRefreshRate Family120[] = {{120, 1}, {120000, 1001}, {11988, 100}, {12012, 100}};
    for (const FTNWKDisplayRefreshRate Rate : Family120)
    {
        Verify(Rate, 30, 4);
        Verify(Rate, 60, 2);
    }
    const FTNWKDisplayRefreshRate Fallback[] = {
        {144, 1}, {165, 1}, {0, 1}, {60, 0}, {59939, 1000}, {60061, 1000}, {120121, 1000}
    };
    for (const FTNWKDisplayRefreshRate Rate : Fallback)
    {
        Verify(Rate, 30, 0);
        Verify(Rate, 60, 0);
    }

    const FTNWKFramePacingDecision Invalid = FTNWKFramePacingPolicy::Choose({60, 1}, 0);
    TestTrue(TEXT("An unspecified cap has no sync or frame interval"),
        Invalid.PresentInterval == 0 && Invalid.FrameIntervalSeconds == 0.0);
    return true;
}
#endif

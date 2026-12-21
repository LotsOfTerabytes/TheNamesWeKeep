#include "TNWKShaderPrepCoordinator.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTNWKShaderPrepCoordinatorTest,
    "TNWK.Platform.ShaderPrep.Lifecycle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTNWKShaderPrepCoordinatorTest::RunTest(const FString& Parameters)
{
    const FGuid Attempt(1, 2, 3, 4);
    const FTNWKShaderPrepBundle Bundle{
        TEXT("BuildFixture"), TEXT("5.8.4-58902052"), 58902052,
        FName(TEXT("D3D12")), FName(TEXT("PCD3D_SM5")), TEXT("TheNamesWeKeep"), FGuid(5, 6, 7, 8),
        TEXT("cache-fixture-hash"), TEXT("shader-library-fixture-hash"), TEXT("8086:a7a0"), TEXT("32.0.101.7077")};
    const FTNWKShaderPrepTask Task{Attempt, Bundle.CacheKey, Bundle.CacheGuid, Bundle.ShaderFormat};
    const FTNWKShaderPrepTask UserCache{Attempt, TEXT("TheNamesWeKeep_usr"), Bundle.CacheGuid, Bundle.ShaderFormat};
    const FTNWKShaderPrepTask WrongGuid{Attempt, Bundle.CacheKey, FGuid(1, 1, 1, 1), Bundle.ShaderFormat};
    const FTNWKShaderPrepTask WrongPlatform{Attempt, Bundle.CacheKey, Bundle.CacheGuid, FName(TEXT("PCD3D_SM6"))};
    const FTNWKShaderPrepTask Stale{FGuid(2, 2, 2, 2), Bundle.CacheKey, Bundle.CacheGuid, Bundle.ShaderFormat};
    constexpr uint32 WorkCount = 17;

    const auto ExpectResult = [this](const TCHAR* Label, FTNWKShaderPrepCoordinator& Flow, ETNWKShaderPrepResult Expected)
    {
        const TOptional<ETNWKShaderPrepResult> Result = Flow.TakeResult();
        TestTrue(Label, Result.IsSet() && Result.GetValue() == Expected);
        TestFalse(TEXT("Terminal result can be consumed only once"), Flow.TakeResult().IsSet());
    };

    FTNWKShaderPrepCoordinator Flow;
    Flow.Start(Attempt, Bundle, 10.0);
    Flow.Update(10.0, 0, false, 0);
    Flow.ObserveWorkCompleted(Task, WorkCount);
    TestFalse(TEXT("Initial zero and completion without begin do not release startup"), Flow.TakeResult().IsSet());

    for (const FTNWKShaderPrepTask& IgnoredTask : {UserCache, WrongGuid, WrongPlatform, Stale})
    {
        Flow.ObserveCacheOpened(IgnoredTask, WorkCount);
        Flow.ObserveWorkBegan(IgnoredTask, WorkCount);
        Flow.ObserveWorkCompleted(IgnoredTask, WorkCount);
        Flow.Update(11.0, 0, false, 0);
        TestFalse(TEXT("Unrelated or stale cache cannot release startup"), Flow.TakeResult().IsSet());
    }

    Flow.ObserveCacheOpened(Task, 0);
    Flow.ObserveWorkBegan(Task, 0);
    Flow.ObserveWorkCompleted(Task, 0);
    Flow.Update(12.0, 0, false, 0);
    TestFalse(TEXT("Empty callbacks cannot release startup"), Flow.TakeResult().IsSet());

    Flow.ObserveCacheOpened(Task, WorkCount);
    Flow.ObserveWorkBegan(Task, WorkCount);
    Flow.ObserveWorkCompleted(Stale, WorkCount);
    Flow.ObserveWorkCompleted(Task, WorkCount - 1);
    Flow.Update(13.0, 0, false, 0);
    TestFalse(TEXT("Partial or stale completion cannot release startup"), Flow.TakeResult().IsSet());

    Flow.ObserveWorkCompleted(Task, WorkCount);
    Flow.Update(14.0, 1, false, 0);
    Flow.Update(15.0, 0, true, 0);
    Flow.Update(16.0, 0, false, 1);
    TestFalse(TEXT("Any remaining, queued or active precache work holds startup"), Flow.TakeResult().IsSet());
    Flow.Update(17.0, 0, false, 0);
    ExpectResult(TEXT("Matched completed work followed by drain allows startup"), Flow, ETNWKShaderPrepResult::Ready);
    Flow.Start(Attempt, Bundle, 18.0);
    Flow.MarkUnavailable();
    TestFalse(TEXT("Late events cannot issue a second release"), Flow.TakeResult().IsSet());

    FTNWKShaderPrepCoordinator MissingBundle;
    FTNWKShaderPrepBundle Unverified = Bundle;
    Unverified.ShaderLibrarySetHash.Reset();
    MissingBundle.Start(Attempt, Unverified, 0.0);
    ExpectResult(TEXT("A missing trusted identity is unavailable"), MissingBundle, ETNWKShaderPrepResult::Unavailable);

    FTNWKShaderPrepCoordinator Unavailable;
    Unavailable.Start(Attempt, Bundle, 0.0);
    Unavailable.MarkUnavailable();
    ExpectResult(TEXT("Native unavailability ends the attempt"), Unavailable, ETNWKShaderPrepResult::Unavailable);

    FTNWKShaderPrepCoordinator TimedOut;
    TimedOut.Start(Attempt, Bundle, 0.0);
    TimedOut.ObserveCacheOpened(Task, WorkCount);
    TimedOut.ObserveWorkBegan(Task, WorkCount);
    TimedOut.ObserveWorkCompleted(Task, WorkCount);
    TimedOut.Update(FTNWKShaderPrepCoordinator::PreparationLimitSeconds + 0.001, 0, false, 0);
    ExpectResult(TEXT("A drain first seen after the deadline does not authorize startup"), TimedOut, ETNWKShaderPrepResult::TimedOut);
    TimedOut.ObserveWorkCompleted(Task, WorkCount);
    TimedOut.Update(200.0, 0, false, 0);
    TestFalse(TEXT("A timed-out attempt ignores late native callbacks"), TimedOut.TakeResult().IsSet());
    return true;
}
#endif

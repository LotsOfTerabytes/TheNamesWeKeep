// The Names We Keep - unofficial fan concept. Cinematics department (US-CIN-01, CIN-02, CIN-07, PHY-10).
// Skip and pause rules, line gates, MusicSilence windows, handoff blend bounds and scene seeds.

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Scene/TNWKSceneAsset.h"
#include "Scene/TNWKSceneLimits.h"
#include "Scene/TNWKSceneRules.h"
#include "UObject/Package.h"

namespace
{
    FTNWKSceneInteractiveSpan MakeSpan(ETNWKSceneInteractiveKind Kind, double Start, double End)
    {
        FTNWKSceneInteractiveSpan Span;
        Span.Kind = Kind;
        Span.StartSeconds = Start;
        Span.EndSeconds = End;
        Span.ConversationId = TEXT("Conv");
        Span.LineId = TEXT("Choice");
        return Span;
    }

    FTNWKSceneLineGate MakeGate(const TCHAR* Line, double At)
    {
        FTNWKSceneLineGate Gate;
        Gate.ConversationId = TEXT("Conv");
        Gate.LineId = FName(Line);
        Gate.AtSeconds = At;
        return Gate;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTNWKSceneSkipRulesTest,
    "TNWK.Cinematics.Scene.SkipRules",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FTNWKSceneSkipRulesTest::RunTest(const FString& Parameters)
{
    UTNWKSceneAsset* Scene = NewObject<UTNWKSceneAsset>(GetTransientPackage());
    Scene->SceneId = TEXT("SC_Test_Skip");
    Scene->InteractiveSpans.Add(MakeSpan(ETNWKSceneInteractiveKind::Choice, 10.0, 15.0));
    Scene->InteractiveSpans.Add(MakeSpan(ETNWKSceneInteractiveKind::PlayableVerb, 30.0, 40.0));
    const double End = 50.0;

    auto Skip = [Scene, End](bool bSeen, double Now) { return FTNWKScenePlaybackRules::EvaluateSkip(*Scene, bSeen, Now, End); };

    TestTrue(TEXT("First playthrough: no skip"), Skip(false, 2.0).Decision == ETNWKSkipDecision::NotSeenBefore);

    FTNWKSkipResult Result = Skip(true, 2.0);
    TestTrue(TEXT("Seen: skip allowed"), Result.IsAllowed());
    TestEqual(TEXT("Skip stops at the choice"), Result.TargetSeconds, 10.0, 1e-9);
    TestEqual(TEXT("Skip names the choice span"), Result.StopsAtSpan, 0);

    TestTrue(TEXT("Never inside a choice"), Skip(true, 12.0).Decision == ETNWKSkipDecision::InsideInteractiveSpan);

    Result = Skip(true, 15.0);
    TestTrue(TEXT("After the choice: allowed"), Result.IsAllowed());
    TestEqual(TEXT("Stops at the playable verb"), Result.TargetSeconds, 30.0, 1e-9);
    TestEqual(TEXT("Names the verb span"), Result.StopsAtSpan, 1);

    TestTrue(TEXT("Never inside a playable verb"), Skip(true, 35.0).Decision == ETNWKSkipDecision::InsideInteractiveSpan);

    Result = Skip(true, 45.0);
    TestTrue(TEXT("Last stretch: allowed"), Result.IsAllowed());
    TestEqual(TEXT("Lands on the end"), Result.TargetSeconds, End, 1e-9);
    TestEqual(TEXT("End has no span"), Result.StopsAtSpan, static_cast<int32>(INDEX_NONE));

    TestTrue(TEXT("Nothing left"), Skip(true, End).Decision == ETNWKSkipDecision::NothingToSkip);

    Scene->bSkippableWhenSeen = false;
    TestTrue(TEXT("Unskippable scene"), Skip(true, 2.0).Decision == ETNWKSkipDecision::NotSkippable);
    Scene->bSkippableWhenSeen = true;
    Scene->bSeamless = true;
    TestTrue(TEXT("Seamless moment is not skipped"), Skip(true, 2.0).Decision == ETNWKSkipDecision::NotSkippable);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTNWKScenePauseRulesTest,
    "TNWK.Cinematics.Scene.PauseRules",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FTNWKScenePauseRulesTest::RunTest(const FString& Parameters)
{
    // CIN-07: pause in every phase, including waits and the held end.
    TestFalse(TEXT("Nothing to pause when idle"), FTNWKScenePlaybackRules::CanPause(ETNWKScenePhase::Idle));
    TestTrue(TEXT("Pause while waiting for prestream"), FTNWKScenePlaybackRules::CanPause(ETNWKScenePhase::WaitingForPrestream));
    TestTrue(TEXT("Pause while waiting for cover"), FTNWKScenePlaybackRules::CanPause(ETNWKScenePhase::WaitingForCover));
    TestTrue(TEXT("Pause while playing"), FTNWKScenePlaybackRules::CanPause(ETNWKScenePhase::Playing));
    TestTrue(TEXT("Pause at a held end"), FTNWKScenePlaybackRules::CanPause(ETNWKScenePhase::HeldAtEnd));

    FTNWKSceneHoldState State;
    TestTrue(TEXT("Runs with no reasons"), State.ShouldTimelineRun() && State.ShouldVoiceRun());

    State.AddHold(TEXT("LineGate"));
    TestFalse(TEXT("Line gate holds the picture"), State.ShouldTimelineRun());
    TestTrue(TEXT("Line gate lets the line finish"), State.ShouldVoiceRun());

    State.AddPause(TEXT("Menu"));
    State.AddPause(TEXT("FocusLost"));
    TestFalse(TEXT("Pause stops voice"), State.ShouldVoiceRun());
    State.RemovePause(TEXT("Menu"));
    TestTrue(TEXT("Pauses stack by reason"), State.IsPaused());
    State.RemovePause(TEXT("FocusLost"));
    TestTrue(TEXT("Voice resumes when every pause clears"), State.ShouldVoiceRun());
    TestFalse(TEXT("Hold still in force"), State.ShouldTimelineRun());
    State.RemoveHold(TEXT("LineGate"));
    TestTrue(TEXT("Timeline resumes"), State.ShouldTimelineRun());

    // Line gates: the picture waits for the line.
    FTNWKLineGateTracker Gates;
    TArray<FTNWKSceneLineGate> GateList;
    GateList.Add(MakeGate(TEXT("L2"), 8.0));
    GateList.Add(MakeGate(TEXT("L1"), 5.0));
    Gates.Reset(GateList);
    TestNull(TEXT("No gate before 5 s"), Gates.FindBlockingGate(4.0));
    const FTNWKSceneLineGate* Blocking = Gates.FindBlockingGate(5.0);
    TestTrue(TEXT("Gates sorted; L1 blocks at 5 s"), Blocking && Blocking->LineId == FName(TEXT("L1")));
    Gates.MarkLineFinished(TEXT("Conv"), TEXT("L2")); // finishing early is allowed
    TestNotNull(TEXT("L1 still blocks"), Gates.FindBlockingGate(6.0));
    Gates.MarkLineFinished(TEXT("Conv"), TEXT("L1"));
    TestNull(TEXT("Both lines done: no hold"), Gates.FindBlockingGate(9.0));
    TestEqual(TEXT("Both gates passed"), Gates.NumPassed(), 2);

    Gates.Reset(GateList);
    Gates.PassGatesBefore(8.0);
    Blocking = Gates.FindBlockingGate(8.0);
    TestTrue(TEXT("Skip passes earlier gates but a gate at the landing point still holds"), Blocking && Blocking->LineId == FName(TEXT("L2")));

    // MusicSilence windows are half-open.
    TArray<FTNWKMusicSilenceWindow> Windows;
    FTNWKMusicSilenceWindow& Window = Windows.AddDefaulted_GetRef();
    Window.StartSeconds = 3.0;
    Window.EndSeconds = 6.0;
    Window.Reason = TEXT("IKnew");
    TestNull(TEXT("Before the window"), FTNWKScenePlaybackRules::FindSilenceWindow(Windows, 2.9));
    TestNotNull(TEXT("At its start"), FTNWKScenePlaybackRules::FindSilenceWindow(Windows, 3.0));
    TestNull(TEXT("At its end"), FTNWKScenePlaybackRules::FindSilenceWindow(Windows, 6.0));

    // CIN-02: handoff blends stay in [0.5, 1.5] s.
    TestEqual(TEXT("Camera in place: 0.5 s"), FTNWKScenePlaybackRules::ComputeHandoffBlendSeconds(0.0, 0.0), 0.5, 1e-9);
    TestEqual(TEXT("Half turn and 5 m: 1.5 s"), FTNWKScenePlaybackRules::ComputeHandoffBlendSeconds(180.0, 500.0), 1.5, 1e-9);
    TestEqual(TEXT("Quarter turn, 2.5 m: 1.0 s"), FTNWKScenePlaybackRules::ComputeHandoffBlendSeconds(-90.0, 250.0), 1.0, 1e-9);
    for (int32 Sample = 0; Sample < 200; ++Sample)
    {
        const double Angle = (Sample * 37 % 720) - 360.0;
        const double Distance = (Sample * 131 % 3000) - 100.0;
        const double Blend = FTNWKScenePlaybackRules::ComputeHandoffBlendSeconds(Angle, Distance);
        if (Blend < TNWKScene::MinHandoffBlendSeconds || Blend > TNWKScene::MaxHandoffBlendSeconds)
        {
            AddError(FString::Printf(TEXT("Blend %.3f s out of bounds for %.0f deg, %.0f cm"), Blend, Angle, Distance));
        }
    }

    // PHY-10: seeds are stable and an authored seed wins.
    UTNWKSceneAsset* A = NewObject<UTNWKSceneAsset>(GetTransientPackage());
    UTNWKSceneAsset* B = NewObject<UTNWKSceneAsset>(GetTransientPackage());
    A->SceneId = TEXT("SC_Test_Seed");
    B->SceneId = TEXT("SC_Test_Seed");
    TestEqual(TEXT("Same scene, same seed"), A->GetEffectiveSeed(), B->GetEffectiveSeed());
    B->PhysicsSeed = 1891;
    TestEqual(TEXT("Authored seed wins"), B->GetEffectiveSeed(), 1891);

    return true;
}

#endif

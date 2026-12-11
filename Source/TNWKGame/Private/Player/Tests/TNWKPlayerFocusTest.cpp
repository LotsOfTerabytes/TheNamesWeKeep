#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Player/TNWKFocusTracker.h"
#include "Player/TNWKPlayerCharacter.h"

namespace TNWKFocusTest
{
    FTNWKFocusCandidate Make(uint32 Handle, const FVector& Location, const FVector& Approach, float Cone = 60.0f)
    {
        FTNWKFocusCandidate C;
        C.Handle = Handle;
        C.Location = Location;
        C.ApproachForward = Approach;
        C.ConeHalfAngleDeg = Cone;
        C.Range = 250.0f;
        return C;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTNWKPlayerFocusTest,
    "TNWK.Player.Focus",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FTNWKPlayerFocusTest::RunTest(const FString& Parameters)
{
    using namespace TNWKFocusTest;
    const FTNWKFocusTuning Tuning;
    constexpr float Dt = 1.0f / 30.0f;

    FTNWKFocusViewer Viewer;
    Viewer.Location = FVector::ZeroVector;
    Viewer.Forward = FVector::ForwardVector;
    Viewer.CameraForward = FVector::ForwardVector;

    // Range: 2.5 m.
    TestTrue(TEXT("In range and cone scores"), FTNWKFocusTracker::Score(Make(1, FVector(200, 0, 0), FVector(-1, 0, 0)), Viewer, false, Tuning) > 0.0f);
    TestTrue(TEXT("Beyond 2.5 m does not"), FTNWKFocusTracker::Score(Make(1, FVector(260, 0, 0), FVector(-1, 0, 0)), Viewer, false, Tuning) < 0.0f);

    // Approach cone: a target that opens away from the player is not focusable from behind.
    TestTrue(TEXT("Wrong side of the approach cone"), FTNWKFocusTracker::Score(Make(1, FVector(150, 0, 0), FVector(1, 0, 0)), Viewer, false, Tuning) < 0.0f);

    // Assist (INT-14) widens cones: 70 degrees off a 60-degree cone fails normally and passes with assist.
    const FVector Approach70 = FRotator(0.0f, 180.0f + 70.0f, 0.0f).Vector();
    const FTNWKFocusCandidate Wide = Make(1, FVector(150, 0, 0), Approach70);
    TestTrue(TEXT("Outside cone without assist"), FTNWKFocusTracker::Score(Wide, Viewer, false, Tuning) < 0.0f);
    TestTrue(TEXT("Inside widened cone with assist"), FTNWKFocusTracker::Score(Wide, Viewer, true, Tuning) > 0.0f);

    // Gain from none is immediate.
    FTNWKFocusTracker Tracker;
    TArray<FTNWKFocusCandidate> Candidates;
    Candidates.Add(Make(10, FVector(120, -40, 0), FVector(-1, 0, 0), 90.0f));
    Candidates.Add(Make(20, FVector(120, 40, 0), FVector(-1, 0, 0), 90.0f));
    Viewer.CameraForward = FRotator(0.0f, -15.0f, 0.0f).Vector();
    TestTrue(TEXT("Focus gained the first frame"), Tracker.Update(Candidates, Viewer, false, Dt, Tuning));
    TestTrue(TEXT("Left candidate focused"), Tracker.GetCurrent() == 10u);

    // Flicker between neighbours never switches inside 0.2 s.
    int32 Switches = 0;
    for (int32 Frame = 0; Frame < 60; ++Frame)
    {
        Viewer.CameraForward = FRotator(0.0f, (Frame % 2 == 0) ? 15.0f : -15.0f, 0.0f).Vector();
        Switches += Tracker.Update(Candidates, Viewer, false, Dt, Tuning) ? 1 : 0;
    }
    TestEqual(TEXT("Alternating best each frame never switches"), Switches, 0);

    // A steady new best switches after the hysteresis, and not before.
    Viewer.CameraForward = FRotator(0.0f, 15.0f, 0.0f).Vector();
    float Waited = 0.0f;
    bool bSwitched = false;
    while (!bSwitched && Waited < 1.0f)
    {
        bSwitched = Tracker.Update(Candidates, Viewer, false, Dt, Tuning);
        Waited += Dt;
    }
    TestTrue(TEXT("Switched to the steady best"), bSwitched && Tracker.GetCurrent() == 20u);
    TestTrue(FString::Printf(TEXT("Switch waited the hysteresis (%.3f s)"), Waited), Waited >= Tuning.HysteresisSeconds - Dt && Waited <= Tuning.HysteresisSeconds + 2.0f * Dt);

    // Losing a candidate that left range is immediate.
    Candidates.Reset();
    TestTrue(TEXT("Focus lost at once when nothing is valid"), Tracker.Update(Candidates, Viewer, false, Dt, Tuning));
    TestTrue(TEXT("No focus"), Tracker.GetCurrent() == 0u);

    // 64 candidates: the C2_03 supper table capacity.
    for (uint32 Index = 0; Index < 64; ++Index)
    {
        Candidates.Add(Make(100 + Index, FVector(100 + (Index % 8) * 10, -40 + (Index / 8) * 10, 0), FVector(-1, 0, 0), 120.0f));
    }
    Tracker.Update(Candidates, Viewer, false, Dt, Tuning);
    TestTrue(TEXT("A focus is chosen among 64"), Tracker.GetCurrent() >= 100u);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTNWKPlayerGaitTest,
    "TNWK.Player.Gait",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FTNWKPlayerGaitTest::RunTest(const FString& Parameters)
{
    auto Gait = [](float Magnitude, bool bStick, bool bWalk, bool bRun) { return ATNWKPlayerCharacter::ResolveGait(Magnitude, bStick, bWalk, bRun); };

    TestTrue(TEXT("Idle at rest"), Gait(0.0f, true, false, false) == ETNWKMoveGait::Idle);
    TestTrue(TEXT("Stick: light deflection walks"), Gait(0.3f, true, false, false) == ETNWKMoveGait::Walk);
    TestTrue(TEXT("Stick: middle deflection jogs"), Gait(0.7f, true, false, false) == ETNWKMoveGait::Jog);
    TestTrue(TEXT("Stick: full deflection runs, no button needed"), Gait(1.0f, true, false, false) == ETNWKMoveGait::Run);
    TestTrue(TEXT("Keys: jog by default"), Gait(1.0f, false, false, false) == ETNWKMoveGait::Jog);
    TestTrue(TEXT("Keys: walk toggle walks"), Gait(1.0f, false, true, false) == ETNWKMoveGait::Walk);
    TestTrue(TEXT("Keys: run held or toggled runs"), Gait(1.0f, false, false, true) == ETNWKMoveGait::Run);
    TestTrue(TEXT("Run wins over the walk toggle"), Gait(1.0f, false, true, true) == ETNWKMoveGait::Run);
    return true;
}

#endif

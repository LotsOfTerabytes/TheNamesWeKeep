#include "Horse/TNWKHorseGaitStateMachine.h"
#include "Horse/TNWKHorseRiderComponent.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

namespace TNWKHorseGaitTests
{
    constexpr EAutomationTestFlags Flags =
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter;
    constexpr float Step = 1.0f / 30.0f;

    /** Steps the machine for Seconds at 30 fps and records each gait entered, in order. */
    void Run(FTNWKGaitStateMachine& Machine, const FTNWKGaitInput& Input, float Seconds, TArray<ETNWKHorseGait>* Entered = nullptr)
    {
        for (float Time = 0.0f; Time < Seconds; Time += Step)
        {
            const ETNWKHorseGait Before = Machine.GetGait();
            const ETNWKHorseGait After = Machine.Advance(Input, Step);
            if (Entered && After != Before)
            {
                Entered->Add(After);
            }
        }
    }

    FTNWKGaitInput Pace(float Value, float Speed = 0.0f)
    {
        FTNWKGaitInput Input;
        Input.PaceIntent = Value;
        Input.ForwardSpeedMetresPerSecond = Speed;
        return Input;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKHorseGaitTransitionsTest, "TNWK.Horses.GaitTransitions", TNWKHorseGaitTests::Flags)

bool FTNWKHorseGaitTransitionsTest::RunTest(const FString& Parameters)
{
    using namespace TNWKHorseGaitTests;
    const FTNWKHorseGaitTable Table = FTNWKHorseGaitTable::MakeDefault();

    // Proposed speeds from the backlog.
    TestEqual(TEXT("Walk 1.7 m/s"), Table.Get(ETNWKHorseGait::Walk).SpeedMetresPerSecond, 1.7f);
    TestEqual(TEXT("Trot 3.5 m/s"), Table.Get(ETNWKHorseGait::Trot).SpeedMetresPerSecond, 3.5f);
    TestEqual(TEXT("Canter 6.0 m/s"), Table.Get(ETNWKHorseGait::Canter).SpeedMetresPerSecond, 6.0f);
    TestEqual(TEXT("Gallop 13 m/s"), Table.Get(ETNWKHorseGait::Gallop).SpeedMetresPerSecond, 13.0f);
    FTNWKHorseGaitTable Sparse;
    TestEqual(TEXT("A missing entry falls back to the default"), Sparse.Get(ETNWKHorseGait::Trot).SpeedMetresPerSecond, 3.5f);

    // Full pace from a standstill climbs one gait at a time, never skipping.
    FTNWKGaitStateMachine Machine(Table);
    TArray<ETNWKHorseGait> Entered;
    Run(Machine, Pace(1.0f), 5.0f, &Entered);
    const TArray<ETNWKHorseGait> Climb = { ETNWKHorseGait::Walk, ETNWKHorseGait::Trot, ETNWKHorseGait::Canter, ETNWKHorseGait::Gallop };
    TestTrue(TEXT("Stand, walk, trot, canter, gallop in order"), Entered == Climb);

    // Releasing pace stops at once; Stop holds while moving and settles into Stand when still.
    Machine.Advance(Pace(0.0f, 13.0f), Step);
    TestTrue(TEXT("Zero pace from gallop enters Stop"), Machine.GetGait() == ETNWKHorseGait::Stop);
    Run(Machine, Pace(0.0f, 5.0f), 1.0f);
    TestTrue(TEXT("Stop holds while the horse is still moving"), Machine.GetGait() == ETNWKHorseGait::Stop);
    Machine.Advance(Pace(0.0f, 0.0f), Step);
    TestTrue(TEXT("Stop settles into Stand"), Machine.GetGait() == ETNWKHorseGait::Stand);

    // Hysteresis: trot holds just under its threshold and drops clearly below it.
    Machine.Reset(ETNWKHorseGait::Trot);
    Run(Machine, Pace(0.33f, 3.5f), 2.0f);
    TestTrue(TEXT("Trot holds at 0.33 (threshold 0.35, hysteresis 0.05)"), Machine.GetGait() == ETNWKHorseGait::Trot);
    Run(Machine, Pace(0.2f, 3.5f), 2.0f);
    TestTrue(TEXT("Trot drops to walk at 0.2"), Machine.GetGait() == ETNWKHorseGait::Walk);

    // Dwell: no change before the current gait's minimum dwell.
    Machine.Reset(ETNWKHorseGait::Walk);
    Machine.Advance(Pace(1.0f, 1.7f), Step);
    TestTrue(TEXT("Walk does not step up before its dwell"), Machine.GetGait() == ETNWKHorseGait::Walk);

    // Back only from a standstill, with back intent and no pace.
    FTNWKGaitInput Back;
    Back.bBackIntent = true;
    Machine.Reset(ETNWKHorseGait::Stand);
    Back.ForwardSpeedMetresPerSecond = 1.0f;
    Machine.Advance(Back, Step);
    TestTrue(TEXT("No backing while still moving forward"), Machine.GetGait() == ETNWKHorseGait::Stand);
    Back.ForwardSpeedMetresPerSecond = 0.0f;
    Machine.Advance(Back, Step);
    TestTrue(TEXT("Backing from a standstill"), Machine.GetGait() == ETNWKHorseGait::Back);
    Machine.Advance(Pace(0.5f), Step);
    TestTrue(TEXT("Pace ends backing through Stand"), Machine.GetGait() == ETNWKHorseGait::Stand);
    Machine.Reset(ETNWKHorseGait::Walk);
    FTNWKGaitInput WalkBack = Pace(0.0f, 1.7f);
    WalkBack.bBackIntent = true;
    Machine.Advance(WalkBack, Step);
    TestTrue(TEXT("Back intent while walking stops first"), Machine.GetGait() == ETNWKHorseGait::Stop);

    // Rear: plays in full, ignores input, ends in Stand; refused at canter and gallop.
    FTNWKGaitInput Rear;
    Rear.bRearRequested = true;
    Machine.Reset(ETNWKHorseGait::Stand);
    Machine.Advance(Rear, Step);
    TestTrue(TEXT("Rear from Stand"), Machine.GetGait() == ETNWKHorseGait::Rear);
    Run(Machine, Pace(1.0f), Table.RearDurationSeconds * 0.5f);
    TestTrue(TEXT("Rear ignores pace while it plays"), Machine.GetGait() == ETNWKHorseGait::Rear);
    Run(Machine, Pace(0.0f), Table.RearDurationSeconds);
    TestTrue(TEXT("Rear ends in Stand"), Machine.GetGait() == ETNWKHorseGait::Stand);
    Machine.Reset(ETNWKHorseGait::Gallop);
    FTNWKGaitInput GallopRear = Pace(1.0f, 13.0f);
    GallopRear.bRearRequested = true;
    Machine.Advance(GallopRear, Step);
    TestTrue(TEXT("No rear at a gallop"), Machine.GetGait() == ETNWKHorseGait::Gallop);

    // Winded: a galloping horse drops to canter at once and pace caps at canter.
    FTNWKGaitInput Winded = Pace(1.0f, 13.0f);
    Winded.bGallopAllowed = false;
    Machine.Advance(Winded, Step);
    TestTrue(TEXT("Winded gallop drops to canter"), Machine.GetGait() == ETNWKHorseGait::Canter);
    Run(Machine, Winded, 3.0f);
    TestTrue(TEXT("Winded pace caps at canter"), Machine.GetGait() == ETNWKHorseGait::Canter);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKHorseRiderPostureTest, "TNWK.Horses.RiderPosture", TNWKHorseGaitTests::Flags)

bool FTNWKHorseRiderPostureTest::RunTest(const FString& Parameters)
{
    // Criterion 3: the pelvis stays within 2 cm of the saddle at every gait, by construction of the targets.
    const FTNWKHorseGaitTable Table = FTNWKHorseGaitTable::MakeDefault();
    for (uint8 Value = 0; Value <= static_cast<uint8>(ETNWKHorseGait::Rear); ++Value)
    {
        const ETNWKHorseGait Gait = static_cast<ETNWKHorseGait>(Value);
        const float Offset = static_cast<float>(Table.Get(Gait).RiderPosture.PelvisOffsetCm.Size());
        TestTrue(FString::Printf(TEXT("Gait %d pelvis target within 2 cm"), Value), Offset <= FTNWKRiderPostureTarget::MaxPelvisOffsetCm);
    }
    FTNWKHorseGaitTable Authored;
    FTNWKGaitSettings Bad = FTNWKGaitSettings::MakeDefault(ETNWKHorseGait::Trot);
    Bad.RiderPosture.PelvisOffsetCm = FVector(0.0, 0.0, 6.0);
    Authored.Gaits.Add(Bad);
    TestTrue(TEXT("An authored 6 cm posting rise is clamped to 2 cm"),
        Authored.Get(ETNWKHorseGait::Trot).RiderPosture.PelvisOffsetCm.Size() <= FTNWKRiderPostureTarget::MaxPelvisOffsetCm + KINDA_SMALL_NUMBER);

    // Mount and dismount rules, the same from either side.
    FTNWKMountQuery Query;
    TestTrue(TEXT("A still, riderless horse with a clear side can be mounted"),
        UTNWKHorseRiderComponent::EvaluateMount(Query) == ETNWKMountRefusal::None);
    Query.bRiderImplementsInterface = false;
    TestTrue(TEXT("Only riders mount"), UTNWKHorseRiderComponent::EvaluateMount(Query) == ETNWKMountRefusal::NotARider);
    Query.bRiderImplementsInterface = true;
    Query.Gait = ETNWKHorseGait::Trot;
    Query.GroundSpeedMetresPerSecond = 3.5f;
    TestTrue(TEXT("No mounting a trotting horse"), UTNWKHorseRiderComponent::EvaluateMount(Query) == ETNWKMountRefusal::HorseMoving);
    Query.Gait = ETNWKHorseGait::Rear;
    Query.GroundSpeedMetresPerSecond = 0.0f;
    TestTrue(TEXT("No mounting a rearing horse"), UTNWKHorseRiderComponent::EvaluateMount(Query) == ETNWKMountRefusal::HorseRearing);
    Query.Gait = ETNWKHorseGait::Stand;
    Query.bSideClear = false;
    TestTrue(TEXT("A blocked side refuses; the other side is tried by the caller"),
        UTNWKHorseRiderComponent::EvaluateMount(Query) == ETNWKMountRefusal::SideBlocked);
    Query.bSideClear = true;
    Query.State = ETNWKMountState::Mounted;
    TestTrue(TEXT("One rider per saddle"), UTNWKHorseRiderComponent::EvaluateMount(Query) == ETNWKMountRefusal::Occupied);
    TestTrue(TEXT("A seated rider may dismount at a standstill"),
        UTNWKHorseRiderComponent::EvaluateDismount(Query) == ETNWKMountRefusal::None);
    Query.Gait = ETNWKHorseGait::Gallop;
    Query.GroundSpeedMetresPerSecond = 13.0f;
    TestTrue(TEXT("No dismounting at a gallop"), UTNWKHorseRiderComponent::EvaluateDismount(Query) == ETNWKMountRefusal::HorseMoving);
    Query.State = ETNWKMountState::Riderless;
    TestTrue(TEXT("Nobody to dismount"), UTNWKHorseRiderComponent::EvaluateDismount(Query) == ETNWKMountRefusal::NoRider);
    return true;
}
#endif

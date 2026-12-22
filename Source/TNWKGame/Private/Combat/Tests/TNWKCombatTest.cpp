// TNWK.Combat.*: the rules of restraint, with no world behind them.

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Combat/TNWKCombatMachine.h"
#include "Misc/AutomationTest.h"

namespace TNWKCombatTests
{
    constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

    struct FCombatHarness
    {
        FTNWKCombatMachine Machine;
        FTNWKCombatInput Input;
        TArray<FTNWKCombatEvent> All;

        FCombatHarness() { Input.DeltaSeconds = 0.05f; }

        int32 Add(FName VictimClass, const FVector& Where, float Resolve = 1.0f)
        {
            FTNWKCombatTarget Person;
            Person.Class = VictimClass;
            Person.Location = Where;
            Person.Resolve = Resolve;
            return Machine.AddTarget(Person);
        }

        void Keep()
        {
            All.Append(Machine.Events);
            Machine.Events.Reset();
        }

        void Run(float Seconds)
        {
            for (float Done = 0.0f; Done < Seconds; Done += Input.DeltaSeconds)
            {
                Machine.Step(Input);
                Keep();
                Input.bFirePressed = Input.bHandsPressed = Input.bDisarmPressed = Input.bRestrainPressed = false;
                Input.bWarnPressed = Input.bDrawPressed = Input.bReloadPressed = Input.bDropPressed = false;
            }
        }

        void Shoot(int32 Id, ETNWKHitZone Where)
        {
            Machine.ResolveShot(Id, Where);
            Keep();
        }

        int32 Count(ETNWKCombatEventKind Kind, FName Act = NAME_None) const
        {
            int32 Total = 0;
            for (const FTNWKCombatEvent& Each : All) { Total += Each.Kind == Kind && (Act.IsNone() || Each.Act == Act) ? 1 : 0; }
            return Total;
        }

        ETNWKPosture PostureOf(int32 Id) const
        {
            const FTNWKCombatTarget* Target = Machine.FindTarget(Id);
            return Target ? Target->Posture : ETNWKPosture::Dead;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKCombatHandsTest, "TNWK.Combat.HandsAreEnough", TNWKCombatTests::Flags)

bool FTNWKCombatHandsTest::RunTest(const FString& Parameters)
{
    using namespace TNWKCombatTests;

    // C1_01 criterion 1: three guards, no weapon drawn, nobody hurt. By hold and by toggle.
    for (const bool bToggle : { false, true })
    {
        FCombatHarness Fight;
        Fight.Machine.Settings.bToggleHolds = bToggle;
        const int32 Guards[] = { Fight.Add(TEXT("security"), FVector(100, 0, 0)), Fight.Add(TEXT("security"), FVector(2100, 0, 0)), Fight.Add(TEXT("security"), FVector(4100, 0, 0)) };
        for (int32 Index = 0; Index < 3; ++Index)
        {
            Fight.Input.Player = FVector(2000.0 * Index, 0, 0);
            Fight.Input.bHandsPressed = true;
            Fight.Input.bHandsDown = true;
            Fight.Run(1.0f);
            TestTrue(TEXT("Held"), Fight.PostureOf(Guards[Index]) == ETNWKPosture::Held);
            if (bToggle) { Fight.Input.bHandsDown = false; }
            Fight.Input.bDisarmPressed = true;
            Fight.Run(0.5f);
            TestFalse(TEXT("Disarmed"), Fight.Machine.FindTarget(Guards[Index])->bArmed);
            Fight.Input.bRestrainPressed = true;
            Fight.Input.bRestrainDown = !bToggle;
            Fight.Run(0.8f);
            TestTrue(TEXT("Tied"), Fight.PostureOf(Guards[Index]) == ETNWKPosture::Restrained);
            Fight.Input.bRestrainDown = false;
            Fight.Input.bHandsDown = false;
            Fight.Run(1.0f);
        }
        TestEqual(TEXT("Nobody left fighting"), Fight.Machine.NumFighting(), 0);
        TestEqual(TEXT("No killing"), Fight.Count(ETNWKCombatEventKind::Conduct, TEXT("kill")), 0);
        TestEqual(TEXT("Nothing for the record"), Fight.Count(ETNWKCombatEventKind::Conduct), 0);
        TestTrue(TEXT("The weapon never left the holster"), Fight.Machine.GetStance() == ETNWKWeaponStance::Holstered);
    }

    // A press shoves, a running press tackles, and a man tackled gets up again unless something is done.
    FCombatHarness Fight;
    const int32 Man = Fight.Add(TEXT("hostile"), FVector(120, 0, 0));
    Fight.Input.bHandsPressed = true;
    Fight.Input.bHandsDown = true;
    Fight.Run(0.1f);
    Fight.Input.bHandsDown = false;
    Fight.Run(0.4f);
    TestTrue(TEXT("Shoved"), Fight.PostureOf(Man) == ETNWKPosture::Staggered);
    Fight.Run(2.0f);
    TestTrue(TEXT("Steady again"), Fight.PostureOf(Man) == ETNWKPosture::Standing);
    Fight.Input.bRunning = true;
    Fight.Input.bHandsPressed = true;
    Fight.Run(0.5f);
    TestTrue(TEXT("Tackled"), Fight.PostureOf(Man) == ETNWKPosture::Down);
    Fight.Input.bRunning = false;
    Fight.Run(5.0f);
    TestTrue(TEXT("On his feet"), Fight.PostureOf(Man) == ETNWKPosture::Standing);

    for (int32 Which = static_cast<int32>(ETNWKCombatMove::Shove); Which < static_cast<int32>(ETNWKCombatMove::Count); ++Which)
    {
        const FTNWKMoveSpec& Spec = FTNWKCombatMachine::SpecOf(static_cast<ETNWKCombatMove>(Which));
        TestTrue(TEXT("Readable, and sooner than a gun"), Spec.Anticipation >= 0.25f && Spec.Anticipation < FTNWKCombatMachine::DrawSeconds);
    }
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKCombatConductTest, "TNWK.Combat.ConductMapping", TNWKCombatTests::Flags)

bool FTNWKCombatConductTest::RunTest(const FString& Parameters)
{
    using namespace TNWKCombatTests;
    for (const TCHAR* Name : { TEXT("hostile"), TEXT("security"), TEXT("lawman"), TEXT("civilian"), TEXT("worker"), TEXT("surrendered") })
    {
        const FName VictimClass(Name);
        const bool bGaveUp = VictimClass == FName(TEXT("surrendered"));
        FCombatHarness Fight;
        const int32 Man = Fight.Add(bGaveUp ? FName(TEXT("hostile")) : VictimClass, FVector(600, 0, 0));
        if (bGaveUp) { TestTrue(TEXT("He gives up"), Fight.Machine.SetPosture(Man, ETNWKPosture::HandsUp)); }
        Fight.Keep();

        Fight.Input.bAim = true;
        Fight.Input.AimedAt = Man;
        Fight.Run(4.0f);
        TestEqual(FString::Printf(TEXT("%s: one threat, however long"), Name), Fight.Count(ETNWKCombatEventKind::Conduct), 1);
        TestEqual(FString::Printf(TEXT("%s: a threat"), Name), Fight.Count(ETNWKCombatEventKind::Conduct, TEXT("threaten")), 1);
        Fight.Shoot(Man, ETNWKHitZone::Limb);
        TestEqual(FString::Printf(TEXT("%s: one assault"), Name), Fight.Count(ETNWKCombatEventKind::Conduct, TEXT("assault")), 1);
        Fight.Shoot(Man, ETNWKHitZone::Head);
        Fight.Shoot(Man, ETNWKHitZone::Head);
        TestEqual(FString::Printf(TEXT("%s: one killing"), Name), Fight.Count(ETNWKCombatEventKind::Conduct, TEXT("kill")), 1);
        TestEqual(FString::Printf(TEXT("%s: three acts in all"), Name), Fight.Count(ETNWKCombatEventKind::Conduct), 3);
        for (const FTNWKCombatEvent& Each : Fight.All)
        {
            if (Each.Kind == ETNWKCombatEventKind::Conduct) { TestTrue(FString::Printf(TEXT("%s: recorded as what he was"), Name), Each.VictimClass == VictimClass); }
        }

        // Hands on someone who is not in the fight are an assault, once.
        FCombatHarness Shoving;
        const int32 Other = Shoving.Add(bGaveUp ? FName(TEXT("hostile")) : VictimClass, FVector(120, 0, 0));
        if (bGaveUp) { Shoving.Machine.SetPosture(Other, ETNWKPosture::HandsUp); }
        for (int32 Times = 0; Times < 2; ++Times)
        {
            Shoving.Input.bHandsPressed = true;
            Shoving.Run(1.0f);
        }
        TestEqual(FString::Printf(TEXT("%s: shoving"), Name), Shoving.Count(ETNWKCombatEventKind::Conduct, TEXT("assault")), FTNWKCombatMachine::IsHandsAssault(VictimClass) ? 1 : 0);
    }
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKCombatProtectedTest, "TNWK.Combat.ProtectedFilter", TNWKCombatTests::Flags)

bool FTNWKCombatProtectedTest::RunTest(const FString& Parameters)
{
    using namespace TNWKCombatTests;
    for (const TCHAR* Name : { TEXT("player"), TEXT("principal"), TEXT("resident") })
    {
        FCombatHarness Fight;
        const int32 Friend = Fight.Add(Name, FVector(120, 0, 0));
        for (int32 Which = static_cast<int32>(ETNWKCombatMove::Shove); Which < static_cast<int32>(ETNWKCombatMove::Count); ++Which)
        {
            TestEqual(FString::Printf(TEXT("%s: no move takes them"), Name), Fight.Machine.FindFor(static_cast<ETNWKCombatMove>(Which), FVector::ZeroVector, FVector::ForwardVector), static_cast<int32>(INDEX_NONE));
        }
        Fight.Input.bAim = true;
        Fight.Input.AimedAt = Friend;
        Fight.Run(3.0f);
        TestTrue(FString::Printf(TEXT("%s: the muzzle stays down"), Name), Fight.Machine.GetStance() == ETNWKWeaponStance::Lowered);
        Fight.Input.bFirePressed = true;
        Fight.Run(0.1f);
        Fight.Shoot(Friend, ETNWKHitZone::Head);
        TestEqual(FString::Printf(TEXT("%s: the mission is told"), Name), Fight.Count(ETNWKCombatEventKind::ProtectedHarm), 1);
        TestEqual(FString::Printf(TEXT("%s: no act is written"), Name), Fight.Count(ETNWKCombatEventKind::Conduct), 0);
        TestEqual(FString::Printf(TEXT("%s: nothing plays"), Name), Fight.Count(ETNWKCombatEventKind::PostureChanged), 0);
        TestTrue(FString::Printf(TEXT("%s: unhurt"), Name), Fight.PostureOf(Friend) == ETNWKPosture::Standing);
    }

    // Archie nearby: no fight, whoever else is there.
    FCombatHarness Yard;
    FTNWKCombatTarget Child;
    Child.Class = TEXT("resident");
    Child.bChild = true;
    Child.Location = FVector(-1500, 0, 0);
    Yard.Machine.AddTarget(Child);
    const int32 Man = Yard.Add(TEXT("hostile"), FVector(120, 0, 0));
    Yard.Input.bAim = true;
    Yard.Input.AimedAt = Man;
    Yard.Input.bHandsPressed = true;
    Yard.Run(3.0f);
    TestTrue(TEXT("Nobody draws near a child"), Yard.Machine.GetStance() == ETNWKWeaponStance::Holstered);
    TestEqual(TEXT("Nobody fights near a child"), Yard.All.Num(), 0);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKCombatSurrenderTest, "TNWK.Combat.SurrenderHolds", TNWKCombatTests::Flags)

bool FTNWKCombatSurrenderTest::RunTest(const FString& Parameters)
{
    using namespace TNWKCombatTests;
    FCombatHarness Fight;
    const int32 Easy = Fight.Add(TEXT("hostile"), FVector(300, 0, 0), 0.5f);
    Fight.Run(30.0f);
    TestTrue(TEXT("Left alone, he does not give up"), Fight.PostureOf(Easy) == ETNWKPosture::Standing);
    Fight.Input.bAim = true;
    Fight.Input.AimedAt = Easy;
    Fight.Run(0.8f);
    Fight.Input.bWarnPressed = true;
    Fight.Run(2.0f);
    TestTrue(TEXT("At gunpoint and warned, he does"), Fight.PostureOf(Easy) == ETNWKPosture::HandsUp);
    Fight.Input.bAim = false;
    Fight.Input.AimedAt = INDEX_NONE;
    Fight.Run(120.0f);
    TestTrue(TEXT("And it holds"), Fight.PostureOf(Easy) == ETNWKPosture::HandsUp);
    TestFalse(TEXT("Even if the AI asks otherwise"), Fight.Machine.SetPosture(Easy, ETNWKPosture::Standing));
    TestEqual(TEXT("Without a shot"), Fight.Count(ETNWKCombatEventKind::ShotFired), 0);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKCombatWeaponTest, "TNWK.Combat.FewRounds", TNWKCombatTests::Flags)

bool FTNWKCombatWeaponTest::RunTest(const FString& Parameters)
{
    using namespace TNWKCombatTests;
    FCombatHarness Fight;
    Fight.Input.bFirePressed = true;
    Fight.Run(0.2f);
    TestEqual(TEXT("A holstered weapon does not fire"), Fight.Count(ETNWKCombatEventKind::ShotFired), 0);
    Fight.Input.bAim = true;
    Fight.Run(0.8f);
    for (int32 Pull = 0; Pull < 7; ++Pull)
    {
        Fight.Input.bFirePressed = true;
        Fight.Run(0.9f);
    }
    TestEqual(TEXT("Five loaded, five fired"), Fight.Count(ETNWKCombatEventKind::ShotFired), 5);
    TestEqual(TEXT("Then only the click"), Fight.Count(ETNWKCombatEventKind::DryFire), 2);
    Fight.Input.bReloadPressed = true;
    Fight.Run(6.0f);
    TestEqual(TEXT("One press fills it"), Fight.Machine.GetLoaded(), 6);
    TestEqual(TEXT("From the few carried"), Fight.Machine.GetSpare(), 0);
    TestEqual(TEXT("And no more than twelve"), Fight.Machine.AddRounds(50), FTNWKCombatMachine::MaxSpare);
    Fight.Input.bDropPressed = true;
    Fight.Run(0.1f);
    TestFalse(TEXT("Let go"), Fight.Machine.HasWeapon());
    TestTrue(TEXT("Its rounds go with it"), Fight.All.Last().Kind == ETNWKCombatEventKind::WeaponDropped && Fight.All.Last().Rounds == 6);

    double Along = 0.0;
    const FVector Eye(0, 0, 160);
    const auto HitAt = [&Eye, &Along](double Up, double Side) { return FTNWKCombatMachine::RayHit(Eye, FVector(1000, Side, Up) - Eye, FVector(1000, 0, 0), true, Along); };
    TestTrue(TEXT("Head"), HitAt(165, 0) == ETNWKHitZone::Head);
    TestTrue(TEXT("Body"), HitAt(120, 0) == ETNWKHitZone::Body);
    TestTrue(TEXT("Leg"), HitAt(50, 0) == ETNWKHitZone::Limb);
    TestTrue(TEXT("Arm"), HitAt(120, 22) == ETNWKHitZone::Limb);
    TestTrue(TEXT("Past him"), HitAt(120, 60) == ETNWKHitZone::None);
    TestTrue(TEXT("Behind"), FTNWKCombatMachine::RayHit(Eye, FVector(-1, 0, 0), FVector(1000, 0, 0), true, Along) == ETNWKHitZone::None);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKCombatTimeTest, "TNWK.Combat.TimeGuard", TNWKCombatTests::Flags)

bool FTNWKCombatTimeTest::RunTest(const FString& Parameters)
{
    TestTrue(TEXT("Real time"), FTNWKTimeGuard::IsRealTime(1.0f, 1.0f));
    TestFalse(TEXT("A slowed world"), FTNWKTimeGuard::IsRealTime(0.4f, 1.0f));
    TestFalse(TEXT("A slowed player"), FTNWKTimeGuard::IsRealTime(1.0f, 0.9f));

    // The machine itself takes the same time for the same work whether anyone is aiming or not.
    using namespace TNWKCombatTests;
    FCombatHarness Fight;
    const int32 Man = Fight.Add(TEXT("hostile"), FVector(600, 0, 0), 4.0f);
    Fight.Machine.SetPosture(Man, ETNWKPosture::Staggered);
    Fight.Input.bAim = true;
    Fight.Input.AimedAt = Man;
    Fight.Run(1.2f);
    TestTrue(TEXT("Not yet"), Fight.PostureOf(Man) == ETNWKPosture::Staggered);
    Fight.Run(0.3f);
    TestTrue(TEXT("On time"), Fight.PostureOf(Man) == ETNWKPosture::Standing);
    return !HasAnyErrors();
}

#endif

// TNWK.Combat.*: the rules of restraint, with no world behind them.

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Combat/TNWKCombatFoes.h"
#include "Combat/TNWKCombatMachine.h"
#include "Combat/TNWKGunfight.h"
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKCombatFoesTest, "TNWK.Combat.Foes", TNWKCombatTests::Flags)

bool FTNWKCombatFoesTest::RunTest(const FString& Parameters)
{
    using namespace TNWKCombatTests;
    struct FBout
    {
        FCombatHarness Fight;
        FTNWKCombatFoes Foes;
        FTNWKFoeInput Input;
        TArray<FTNWKFoeEvent> Seen;

        void Run(float Seconds)
        {
            for (float Done = 0.0f; Done < Seconds; Done += 0.05f)
            {
                Fight.Run(0.04f);
                Input.DeltaSeconds = 0.05f;
                Input.Player = Fight.Input.Player;
                Foes.Step(Fight.Machine, Input);
                Seen.Append(Foes.Events);
                Foes.Events.Reset();
            }
        }
        int32 Count(ETNWKFoeEventKind Kind) const
        {
            int32 Total = 0;
            for (const FTNWKFoeEvent& Each : Seen) { Total += Each.Kind == Kind ? 1 : 0; }
            return Total;
        }
        int32 AddFists(const FVector& Where)
        {
            const int32 Id = Fight.Add(TEXT("hostile"), Where, 0.6f);
            Fight.Machine.FindTarget(Id)->bArmed = false;
            Foes.Add(Id, ETNWKFoeKind::Fists);
            return Id;
        }
    };

    // Doing nothing loses, but not at once.
    FBout Idle;
    Idle.AddFists(FVector(100, 0, 0));
    Idle.AddFists(FVector(80, 60, 0));
    Idle.Run(8.0f);
    TestFalse(TEXT("Eight seconds of it is not the end"), Idle.Foes.IsPlayerDown());
    Idle.Run(40.0f);
    TestTrue(TEXT("Standing there loses"), Idle.Foes.IsPlayerDown());
    TestEqual(TEXT("Down is said once"), Idle.Count(ETNWKFoeEventKind::PlayerDown), 1);

    // A guard, held, is enough to lose nothing and win slowly; from behind it is no help.
    FBout Guarded;
    const int32 One = Guarded.AddFists(FVector(100, 0, 0));
    Guarded.Input.bGuardUp = true;
    Guarded.Run(30.0f);
    TestEqual(TEXT("Nothing lands on a raised guard"), Guarded.Count(ETNWKFoeEventKind::BlowLanded), 0);
    TestTrue(TEXT("And he tires of it"), Guarded.Fight.PostureOf(One) == ETNWKPosture::HandsUp);
    FBout Behind;
    Behind.AddFists(FVector(-100, 0, 0));
    Behind.Input.bGuardUp = true;
    Behind.Run(5.0f);
    TestTrue(TEXT("A guard covers the front"), Behind.Count(ETNWKFoeEventKind::BlowLanded) > 0);

    // Nothing but the shove button, one press a second, beats the two of them.
    FBout Shoving;
    const int32 Two[] = { Shoving.AddFists(FVector(100, 20, 0)), Shoving.AddFists(FVector(100, -20, 0)) };
    for (int32 Second = 0; Second < 25; ++Second)
    {
        if (Shoving.Fight.PostureOf(Two[0]) == ETNWKPosture::HandsUp && Shoving.Fight.PostureOf(Two[1]) == ETNWKPosture::HandsUp) { break; }
        Shoving.Fight.Input.bHandsPressed = true;
        Shoving.Fight.Input.bHandsDown = true;
        Shoving.Run(0.05f);
        Shoving.Fight.Input.bHandsDown = false;
        Shoving.Run(0.95f);
    }
    TestTrue(TEXT("One button is enough"), Shoving.Fight.PostureOf(Two[0]) == ETNWKPosture::HandsUp && Shoving.Fight.PostureOf(Two[1]) == ETNWKPosture::HandsUp);
    TestFalse(TEXT("And Amos is on his feet"), Shoving.Foes.IsPlayerDown());
    FBout Early;
    const int32 Swinging = Early.AddFists(FVector(100, 0, 0));
    while (Early.Foes.Find(Swinging)->Act != ETNWKFoeAct::WindUp) { Early.Run(0.05f); }
    Early.Fight.Input.bHandsPressed = true;
    Early.Run(0.9f);
    TestEqual(TEXT("A shove stops a blow that was coming"), Early.Count(ETNWKFoeEventKind::BlowBroken), 1);
    TestEqual(TEXT("And it never lands"), Early.Count(ETNWKFoeEventKind::BlowLanded), 0);
    TestEqual(TEXT("None of it is a crime"), Shoving.Fight.Count(ETNWKCombatEventKind::Conduct), 0);

    // The long gun: seen coming for seconds, wide once, then true.
    FBout Coach;
    const int32 Guard = Coach.Fight.Add(TEXT("security"), FVector(500, 0, 0), 0.6f);
    Coach.Foes.Add(Guard, ETNWKFoeKind::LongGun);
    Coach.Run(5.0f);
    TestEqual(TEXT("Five seconds without a shot"), Coach.Count(ETNWKFoeEventKind::ShotWide), 0);
    Coach.Run(1.5f);
    TestEqual(TEXT("The first goes wide"), Coach.Count(ETNWKFoeEventKind::ShotWide), 1);
    TestFalse(TEXT("And hurts nobody"), Coach.Foes.IsPlayerDown());
    Coach.Run(3.0f);
    TestTrue(TEXT("The second does not"), Coach.Foes.IsPlayerDown());

    // At gunpoint he stops where he is, and gives it up.
    FBout Held;
    const int32 Still = Held.Fight.Add(TEXT("security"), FVector(500, 0, 0), 0.6f);
    Held.Foes.Add(Still, ETNWKFoeKind::LongGun);
    Held.Run(2.5f);
    Held.Fight.Input.bAim = true;
    Held.Fight.Input.AimedAt = Still;
    Held.Run(9.0f);
    TestTrue(TEXT("He gives up"), Held.Fight.PostureOf(Still) == ETNWKPosture::HandsUp);
    TestEqual(TEXT("Without a shot from anyone"), Held.Count(ETNWKFoeEventKind::ShotWide) + Held.Fight.Count(ETNWKCombatEventKind::ShotFired), 0);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKCombatGunfightTest, "TNWK.Combat.Gunfight", TNWKCombatTests::Flags)

bool FTNWKCombatGunfightTest::RunTest(const FString& Parameters)
{
    using namespace TNWKCombatTests;
    struct FStand
    {
        FCombatHarness Fight;
        FTNWKGunfight Guns;
        FTNWKGunInput Input;
        TArray<FTNWKGunEvent> Seen;
        TArray<float> SeenAt;
        float Clock = 0.0f;
        int32 MostUp = 0;
        bool bOpen = true;

        explicit FStand(int32 Seed) { Guns.Reset(Seed); Input.DeltaSeconds = 0.05f; }
        int32 Join(float Nerve, bool bShotgun = false)
        {
            const int32 Id = Fight.Add(TEXT("hostile"), FVector(1500, 0, 0), FTNWKGunfight::ResolveOf(Nerve));
            Guns.Add(Id, Nerve, 0.5f, bShotgun, 1);
            return Id;
        }
        void Run(float Seconds)
        {
            for (float Done = 0.0f; Done < Seconds; Done += 0.05f)
            {
                Fight.Run(0.04f);
                int32 Up = 0;
                for (FTNWKGunHand& Hand : Guns.GetHands()) { Hand.bOpen = bOpen; Hand.bThere = true; Hand.Away = 1500.0; Up += Hand.Act == ETNWKGunAct::Levelled ? 1 : 0; }
                MostUp = FMath::Max(MostUp, Up);
                Guns.Step(Fight.Machine, Input);
                Clock += 0.05f;
                for (const FTNWKGunEvent& Each : Guns.Events) { Seen.Add(Each); SeenAt.Add(Clock); }
                Guns.Events.Reset();
            }
        }
        int32 Count(ETNWKGunEventKind Kind) const
        {
            int32 Total = 0;
            for (const FTNWKGunEvent& Each : Seen) { Total += Each.Kind == Kind ? 1 : 0; }
            return Total;
        }
    };

    // Fair, whatever the dice say.
    int32 Fell = 0;
    for (int32 Seed = 1; Seed <= 40; ++Seed)
    {
        FStand Open(Seed);
        for (int32 Man = 0; Man < 4; ++Man) { Open.Join(1.0f, Man == 0); }
        Open.Run(60.0f);
        Fell += Open.Guns.IsPlayerDown() ? 1 : 0;
        TestTrue(TEXT("Never more than two at once"), Open.MostUp <= FTNWKGunfight::AtOnce);
        float Last = -100.0f;
        TSet<int32> Shot;
        TMap<int32, float> Warned;
        for (int32 Index = 0; Index < Open.Seen.Num(); ++Index)
        {
            const FTNWKGunEvent& Each = Open.Seen[Index];
            if (Each.Kind == ETNWKGunEventKind::Levelled) { Warned.Add(Each.TargetId, Open.SeenAt[Index]); }
            if (Each.Kind == ETNWKGunEventKind::Shot)
            {
                TestTrue(TEXT("Seen coming for a second"), Warned.Contains(Each.TargetId) && Open.SeenAt[Index] - Warned[Each.TargetId] > 1.0f);
                if (!Shot.Contains(Each.TargetId)) { TestFalse(TEXT("Nobody's first shot lands"), Each.bHit); }
                Shot.Add(Each.TargetId);
            }
            if (Each.Kind == ETNWKGunEventKind::PlayerHit)
            {
                TestTrue(TEXT("Time to breathe between hits"), Open.SeenAt[Index] - Last >= FTNWKGunfight::MercySeconds - 0.06f);
                Last = Open.SeenAt[Index];
            }
        }
        TestTrue(TEXT("Not down in the first ten seconds"), !Open.Guns.IsPlayerDown() || Open.SeenAt.Last() > 10.0f);
    }
    TestTrue(FString::Printf(TEXT("A minute in the open against four loses (%d of 40)"), Fell), Fell > 30);

    // Behind something, nothing lands and he gets his breath.
    FStand Hidden(7);
    Hidden.Join(1.0f);
    Hidden.Run(20.0f);
    Hidden.bOpen = false;
    Hidden.Input.bPlayerLow = true;
    const int32 Before = Hidden.Count(ETNWKGunEventKind::PlayerHit);
    Hidden.Run(30.0f);
    TestEqual(TEXT("Nothing comes through cover"), Hidden.Count(ETNWKGunEventKind::PlayerHit), Before);
    TestEqual(TEXT("And he is himself again"), Hidden.Guns.GetHurt(), 0.0f);

    // One word is enough for a man with no nerve; a bold one doesn't hear it.
    FStand Word(3);
    const int32 Meek = Word.Join(0.0f);
    const int32 Bold = Word.Join(1.0f);
    Word.Run(0.8f);
    Word.Fight.Input.bWarnPressed = true;
    Word.Run(1.5f);
    TestTrue(TEXT("He is out of it at a word"), Word.Guns.Find(Meek)->IsOut() || Word.Guns.Find(Meek)->Act == ETNWKGunAct::Running);
    TestTrue(TEXT("The other is not"), !Word.Guns.Find(Bold)->IsOut() && Word.Guns.Find(Bold)->Act != ETNWKGunAct::Running);

    // Wounded, he is out; the friend who did it leaves nothing on Amos's record.
    FStand Helped(11);
    Helped.Join(1.0f);
    Helped.Join(1.0f);
    Helped.Input.Friends = 2;
    Helped.Input.bSpared = true;
    Helped.Run(240.0f);
    TestEqual(TEXT("Friends get there in the end"), Helped.Guns.NumOut(), 2);
    TestEqual(TEXT("Not in Amos's name"), Helped.Fight.Count(ETNWKCombatEventKind::Conduct), 0);
    TestFalse(TEXT("Someone who isn't there isn't hurt"), Helped.Guns.IsPlayerDown());

    // Taking the gun is enough, and calling it off sends the rest away.
    FStand Taken(5);
    const int32 Robbed = Taken.Join(1.0f);
    Taken.Join(1.0f);
    Taken.Run(1.0f);
    Taken.Fight.Machine.FindTarget(Robbed)->bArmed = false;
    Taken.Run(1.2f);
    TestTrue(TEXT("With nothing in his hands he gives up"), Taken.Fight.PostureOf(Robbed) == ETNWKPosture::HandsUp && Taken.Guns.NumOut() == 1);
    Taken.Guns.BreakOff();
    TestEqual(TEXT("And the other goes"), Taken.Guns.NumOut(), 2);

    // Crouched, there is less of him to hit.
    double Along = 0.0;
    const FVector Eye(0, 0, 160);
    TestTrue(TEXT("Over his head"), FTNWKCombatMachine::RayHit(Eye, FVector(1000, 0, 150) - Eye, FVector(1000, 0, 0), true, Along, true) == ETNWKHitZone::None);
    TestTrue(TEXT("But not over a standing man's"), FTNWKCombatMachine::RayHit(Eye, FVector(1000, 0, 150) - Eye, FVector(1000, 0, 0), true, Along) != ETNWKHitZone::None);
    return !HasAnyErrors();
}

#endif

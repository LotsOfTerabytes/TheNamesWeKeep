// The Names We Keep: an unofficial fan concept. Original work.
// US-AI-03: following, doorways, remarks, essential people and Archie's exclusion, with no actor and no level.

#include "Companions/TNWKCombatSpaces.h"
#include "Companions/TNWKCompanionPlanner.h"
#include "Companions/TNWKEssentialRules.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#define TNWK_COMPANION_TEST_FLAGS (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace
{
    constexpr float CompTestStep = 1.0f / 30.0f;

    bool CompTestStand(FVector&)
    {
        return true;
    }

    /** Moves everyone the way the component does, on an open plain. */
    void CompTestMove(FTNWKCompanionPlanner& Planner)
    {
        for (FTNWKCompanion& Each : Planner.GetAll())
        {
            if (Each.bPlace)
            {
                Each.Location = Each.PlaceAt;
                continue;
            }
            const FVector To = Each.Target - Each.Location;
            Each.Location += To.GetClampedToMaxSize2D(Each.Speed * CompTestStep);
            Each.Location.Z = 0.0;
        }
    }

    void CompTestRun(FTNWKCompanionPlanner& Planner, FTNWKCompanionLeader& Leader, float Seconds)
    {
        const int32 Steps = FMath::RoundToInt32(Seconds / CompTestStep);
        for (int32 Step = 0; Step < Steps; ++Step)
        {
            Leader.Location += Leader.Velocity * CompTestStep;
            Leader.ViewLocation = Leader.Location + FVector(0.0, 0.0, 160.0);
            Planner.Update(CompTestStep, Leader, CompTestStand);
            Leader.bCut = false;
            CompTestMove(Planner);
        }
    }

    bool CompTestSeen(const FVector&)
    {
        return false;
    }

    bool CompTestUnseen(const FVector&)
    {
        return true;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKCompanionFollowTest, "TNWK.AI.Companion.FollowPace", TNWK_COMPANION_TEST_FLAGS)
bool FTNWKCompanionFollowTest::RunTest(const FString& Parameters)
{
    FTNWKCompanionPlanner Planner;
    TestTrue(TEXT("Nell joins"), Planner.Add(TEXT("nell")));
    TestFalse(TEXT("only once"), Planner.Add(TEXT("nell")));
    Planner.Find(TEXT("nell"))->Location = FVector(-500.0, 150.0, 0.0);

    FTNWKCompanionLeader Leader;
    Leader.Velocity = FVector(165.0, 0.0, 0.0);
    CompTestRun(Planner, Leader, 12.0f);
    const FTNWKCompanion* Nell = Planner.Find(TEXT("nell"));
    const double Walking = FVector::Dist2D(Nell->Location, Leader.Location);
    TestTrue(FString::Printf(TEXT("beside the player at a walk: %.0f cm"), Walking), Walking > 120.0 && Walking < 260.0);
    TestTrue(TEXT("at the player's pace"), FMath::Abs(Nell->Speed - 165.0f) < 25.0f);

    Leader.Velocity = FVector(500.0, 0.0, 0.0);
    CompTestRun(Planner, Leader, 0.5f);
    TestTrue(TEXT("running within half a second"), Nell->Speed > 480.0f);
    CompTestRun(Planner, Leader, 8.0f);
    TestTrue(TEXT("still beside at a run"), FVector::Dist2D(Nell->Location, Leader.Location) < 300.0);

    Leader.Velocity = FVector::ZeroVector;
    CompTestRun(Planner, Leader, 4.0f);
    const FVector Settled = Nell->Location;
    TestTrue(TEXT("stops with the player"), Nell->Speed == 0.0f);
    TestTrue(TEXT("not on top of them"), FVector::Dist2D(Settled, Leader.Location) > 100.0);
    CompTestRun(Planner, Leader, 5.0f);
    TestTrue(TEXT("and does not fidget"), Settled.Equals(Nell->Location, 1.0));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKCompanionYieldTest, "TNWK.AI.Companion.StepsAside", TNWK_COMPANION_TEST_FLAGS)
bool FTNWKCompanionYieldTest::RunTest(const FString& Parameters)
{
    FTNWKCompanionPlanner Planner;
    Planner.Add(TEXT("nell"));
    // Dead ahead of a walking player.
    Planner.Find(TEXT("nell"))->Location = FVector(250.0, 10.0, 0.0);
    FTNWKCompanionLeader Leader;
    Leader.Velocity = FVector(165.0, 0.0, 0.0);
    double Nearest = 1.0e9;
    for (int32 Step = 0; Step < 150; ++Step)
    {
        CompTestRun(Planner, Leader, CompTestStep);
        Nearest = FMath::Min(Nearest, FVector::Dist2D(Planner.Find(TEXT("nell"))->Location, Leader.Location));
    }
    TestTrue(FString::Printf(TEXT("the player never walks into her: %.0f cm"), Nearest), Nearest > 65.0);

    // Someone waiting is not moved by the player's going, and goes back to waiting after a scene.
    Planner.Wait(TEXT("nell"), FVector(0.0, 900.0, 0.0), 45.0f);
    Planner.Yield(TEXT("nell"), true);
    CompTestRun(Planner, Leader, 1.0f);
    TestTrue(TEXT("a scene has her"), Planner.Find(TEXT("nell"))->Speed == 0.0f);
    Planner.Yield(TEXT("nell"), false);
    CompTestRun(Planner, Leader, 20.0f);
    TestTrue(TEXT("back to her place"), FVector::Dist2D(Planner.Find(TEXT("nell"))->Location, FVector(0.0, 900.0, 0.0)) < 40.0);
    TestTrue(TEXT("facing as asked"), FMath::IsNearlyEqual(Planner.Find(TEXT("nell"))->FaceYaw, 45.0f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKCompanionDoorwayTest, "TNWK.AI.Companion.Doorway", TNWK_COMPANION_TEST_FLAGS)
bool FTNWKCompanionDoorwayTest::RunTest(const FString& Parameters)
{
    // The reading room's 86 cm doorway, passed along +Y by a player with two companions.
    FTNWKCompanionPlanner Planner;
    FTNWKCompanionDoorway Door;
    Door.Centre = FVector(0.0, 900.0, 0.0);
    Door.Through = FVector(0.0, 1.0, 0.0);
    Door.HalfWidth = 43.0;
    Planner.AddDoorway(Door);
    Planner.Add(TEXT("nell"));
    Planner.Add(TEXT("nathan"));
    Planner.Find(TEXT("nell"))->Location = FVector(190.0, 100.0, 0.0);
    Planner.Find(TEXT("nathan"))->Location = FVector(-190.0, 100.0, 0.0);

    FTNWKCompanionLeader Leader;
    Leader.Yaw = 90.0f;
    Leader.ViewForward = FVector(0.0, 1.0, 0.0);
    int32 Together = 0;
    int32 ThroughWall = 0;
    for (int32 Step = 0; Step < 30 * 25; ++Step)
    {
        Leader.Velocity = Leader.Location.Y < 1500.0 ? FVector(0.0, 165.0, 0.0) : FVector::ZeroVector;
        TArray<double, TInlineAllocator<4>> Before;
        for (const FTNWKCompanion& Each : Planner.GetAll())
        {
            Before.Add(Each.Location.Y);
        }
        CompTestRun(Planner, Leader, CompTestStep);
        int32 In = 0;
        for (int32 Index = 0; Index < Planner.GetAll().Num(); ++Index)
        {
            const FVector& At = Planner.GetAll()[Index].Location;
            In += FMath::Abs(At.Y - 900.0) < 40.0 && FMath::Abs(At.X) < 60.0 ? 1 : 0;
            ThroughWall += (Before[Index] < 900.0) != (At.Y < 900.0) && FMath::Abs(At.X) > 43.0 ? 1 : 0;
        }
        Together += In > 1 ? 1 : 0;
    }
    TestTrue(TEXT("one at a time"), Together == 0);
    TestTrue(TEXT("through the opening, never the wall"), ThroughWall == 0);
    for (const FTNWKCompanion& Each : Planner.GetAll())
    {
        TestTrue(TEXT("inside with the player"), Each.Location.Y > 900.0);
        TestFalse(TEXT("clear of the doorway"), FMath::Abs(Each.Location.Y - 900.0) < 120.0 && FMath::Abs(Each.Location.X) < 60.0);
    }

    // The player turns and stands in the doorway: nobody stops beside them in it.
    Leader.Location = FVector(0.0, 900.0, 0.0);
    Leader.Velocity = FVector::ZeroVector;
    CompTestRun(Planner, Leader, 10.0f);
    for (const FTNWKCompanion& Each : Planner.GetAll())
    {
        TestFalse(TEXT("the way out stays open"), FMath::Abs(Each.Location.Y - 900.0) < 100.0 && FMath::Abs(Each.Location.X) < 60.0);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKCompanionCatchUpTest, "TNWK.AI.Companion.CatchUpUnseen", TNWK_COMPANION_TEST_FLAGS)
bool FTNWKCompanionCatchUpTest::RunTest(const FString& Parameters)
{
    FTNWKCompanionPlanner Planner;
    Planner.Add(TEXT("nell"));
    FTNWKCompanionLeader Leader;
    FTNWKCompanion* Nell = Planner.Find(TEXT("nell"));

    // Far off but in view: she runs, and is never moved.
    Nell->Location = FVector(9000.0, 0.0, 0.0);
    for (int32 Step = 0; Step < 60; ++Step)
    {
        Planner.Update(CompTestStep, Leader, CompTestStand);
        TestFalse(TEXT("not while she can be seen"), Nell->bPlace);
    }
    // Far behind: brought up out of sight.
    Nell->Location = FVector(-9000.0, 0.0, 0.0);
    bool bPlaced = false;
    for (int32 Step = 0; Step < 60 && !bPlaced; ++Step)
    {
        Planner.Update(CompTestStep, Leader, CompTestStand);
        bPlaced = Nell->bPlace;
    }
    TestTrue(TEXT("caught up"), bPlaced);
    TestFalse(TEXT("where nobody is looking"), Leader.CanSee(Nell->PlaceAt));
    TestTrue(TEXT("near enough to walk up"), FVector::Dist2D(Nell->PlaceAt, Leader.Location) < 1500.0);

    // A cut: beside the player at once.
    Leader.Location = FVector(50000.0, 0.0, 0.0);
    Leader.bCut = true;
    Planner.Update(CompTestStep, Leader, CompTestStand);
    TestTrue(TEXT("moved with the cut"), Nell->bPlace && FVector::Dist2D(Nell->PlaceAt, Leader.Location) < 300.0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKCompanionRemarkTest, "TNWK.AI.Companion.Remarks", TNWK_COMPANION_TEST_FLAGS)
bool FTNWKCompanionRemarkTest::RunTest(const FString& Parameters)
{
    FTNWKCompanionPlanner Planner;
    Planner.Add(TEXT("nell"));
    FTNWKCompanionLeader Leader;
    FTNWKRemarkScheduler Remarks;
    FTNWKRemarkRule Pool;
    Pool.RemarkId = TEXT("test.pool");
    Pool.CompanionId = TEXT("nell");
    Pool.Place = FVector(1000.0, 0.0, 0.0);
    Pool.Radius = 1500.0f;
    FTNWKRemarkRule After = Pool;
    After.RemarkId = TEXT("test.after");
    After.When = ETNWKRemarkWhen::AfterFight;
    After.Seconds = 5.0f;
    const FTNWKRemarkRule Rules[] = { Pool, After };
    Remarks.SetRules(Rules);

    Leader.bFighting = true;
    int32 Said = 0;
    for (int32 Step = 0; Step < 600; ++Step)
    {
        Said += Remarks.Update(0.1f, Leader, Planner, false) != INDEX_NONE ? 1 : 0;
    }
    TestTrue(TEXT("never over a fight"), Said == 0);
    Leader.bFighting = false;
    for (int32 Step = 0; Step < 600; ++Step)
    {
        Said += Remarks.Update(0.1f, Leader, Planner, true) != INDEX_NONE ? 1 : 0;
    }
    TestTrue(TEXT("never over talk"), Said == 0);
    int32 First = INDEX_NONE;
    for (int32 Step = 0; Step < 3000; ++Step)
    {
        const int32 Due = Remarks.Update(0.1f, Leader, Planner, false);
        First = First == INDEX_NONE ? Due : First;
        Said += Due != INDEX_NONE ? 1 : 0;
    }
    TestTrue(TEXT("the place, once"), Said == 1 && First == 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKEssentialNoDeathTest, "TNWK.AI.Essential.NoDeath", TNWK_COMPANION_TEST_FLAGS)
bool FTNWKEssentialNoDeathTest::RunTest(const FString& Parameters)
{
    FTNWKEssentialRules Rules;
    FTNWKCombatSpaces Spaces;
    FTNWKEscapeRoute Route;
    FTNWKHarm Harm;
    Harm.PersonId = TEXT("nathan");
    Harm.EncounterId = TEXT("enc.a");
    Harm.bMissionRunning = true;
    TestTrue(TEXT("a graze hurts"), Rules.Decide(Harm, Spaces, CompTestUnseen, Route) == ETNWKHarmOutcome::Hurt);
    Harm.bLethal = true;
    TestTrue(TEXT("a fatal hit is an escape"), Rules.Decide(Harm, Spaces, CompTestUnseen, Route) == ETNWKHarmOutcome::Escape);
    TestTrue(TEXT("within eight seconds"), Route.Points.Num() > 0 && Route.Length(Harm.Location) / FTNWKEssentialRules::HelpedSpeed <= 8.0);
    TestTrue(TEXT("they are out of this fight"), Rules.HasLeft(TEXT("nathan")));
    TestTrue(TEXT("a second time restarts"), Rules.Decide(Harm, Spaces, CompTestUnseen, Route) == ETNWKHarmOutcome::RestartCheckpoint);

    Harm.EncounterId = TEXT("enc.b");
    TestTrue(TEXT("nowhere unseen restarts"), Rules.Decide(Harm, Spaces, CompTestSeen, Route) == ETNWKHarmOutcome::RestartCheckpoint);
    Harm.bEscort = true;
    TestTrue(TEXT("an escort restarts"), Rules.Decide(Harm, Spaces, CompTestUnseen, Route) == ETNWKHarmOutcome::RestartCheckpoint);
    Harm.bEscort = false;

    // Inside the fight there is no way out on foot; a placed horse gets them clear.
    Spaces.AddAuthored(TEXT("yard"), FVector::ZeroVector, 3000.0);
    TestTrue(TEXT("no way out of the yard"), Rules.Decide(Harm, Spaces, CompTestUnseen, Route) == ETNWKHarmOutcome::RestartCheckpoint);
    FTNWKEscapeRoute Horse;
    Horse.bByHorse = true;
    Horse.Points.Add(FVector(500.0, 0.0, 0.0));
    Horse.Points.Add(FVector(4000.0, 0.0, 0.0));
    Rules.AddRoute(Horse);
    TestTrue(TEXT("unless a horse is waiting"), Rules.Decide(Harm, Spaces, CompTestUnseen, Route) == ETNWKHarmOutcome::Escape && Route.bByHorse);

    Harm.PersonId = TEXT("bea");
    TestTrue(TEXT("Bea is kept until her own scene"), Rules.IsEssential(TEXT("bea")));
    Rules.SetGone(TEXT("bea"));
    TestTrue(TEXT("and not after"), Rules.Decide(Harm, Spaces, CompTestUnseen, Route) == ETNWKHarmOutcome::Ordinary);
    Harm.PersonId = TEXT("guard_1");
    TestTrue(TEXT("a stranger takes the ordinary rules"), Rules.Decide(Harm, Spaces, CompTestUnseen, Route) == ETNWKHarmOutcome::Ordinary);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKProtectedRestartTest, "TNWK.AI.Protected.Restart", TNWK_COMPANION_TEST_FLAGS)
bool FTNWKProtectedRestartTest::RunTest(const FString& Parameters)
{
    FTNWKEssentialRules Rules;
    const FTNWKCombatSpaces Spaces;
    FTNWKEscapeRoute Route;
    // Everyone world-state/data/world.json protects, in a mission and out of one.
    for (const TCHAR* Id : { TEXT("nell"), TEXT("bea"), TEXT("rosa"), TEXT("nathan"), TEXT("june"), TEXT("archie"), TEXT("tom"), TEXT("silas"), TEXT("bertha"), TEXT("pike"), TEXT("dane"), TEXT("harker"), TEXT("greta"), TEXT("anders"), TEXT("walt"), TEXT("ida"), TEXT("lucy") })
    {
        FTNWKHarm Harm;
        Harm.PersonId = Id;
        Harm.bByPlayer = true;
        TestTrue(TEXT("free roam: the last safe place"), Rules.Decide(Harm, Spaces, CompTestUnseen, Route) == ETNWKHarmOutcome::RestartLastSafe);
        Harm.bMissionRunning = true;
        TestTrue(TEXT("mission: the checkpoint"), Rules.Decide(Harm, Spaces, CompTestUnseen, Route) == ETNWKHarmOutcome::RestartCheckpoint);
        Harm.bBump = true;
        TestTrue(TEXT("a table corner is not an attack"), Rules.Decide(Harm, Spaces, CompTestUnseen, Route) == ETNWKHarmOutcome::Nothing);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKArchieVetoTest, "TNWK.AI.Archie.SpawnVeto", TNWK_COMPANION_TEST_FLAGS)
bool FTNWKArchieVetoTest::RunTest(const FString& Parameters)
{
    FTNWKCombatSpaces Spaces;
    const FName Archie = FTNWKCombatSpaces::ChildId();
    TestTrue(TEXT("anywhere in peace"), Spaces.MayPlace(Archie, FVector::ZeroVector));
    Spaces.NoteFighter(TEXT("a"), FVector::ZeroVector);
    TestFalse(TEXT("not in a fight"), Spaces.MayPlace(Archie, FVector(1000.0, 0.0, 0.0)));
    TestFalse(TEXT("nor within 40 m of one"), Spaces.MayPlace(Archie, FVector(9900.0, 0.0, 0.0)));
    TestTrue(TEXT("beyond that he may be"), Spaces.MayPlace(Archie, FVector(10100.0, 0.0, 0.0)));
    TestTrue(TEXT("others are not his concern"), Spaces.MayPlace(TEXT("nell"), FVector(1000.0, 0.0, 0.0)));
    Spaces.AddShelter(FVector(1000.0, 0.0, 0.0), 300.0);
    TestTrue(TEXT("a shut room is out of it"), Spaces.MayPlace(Archie, FVector(1000.0, 0.0, 0.0)));

    TestFalse(TEXT("no free-roam fight within 150 m of him"), Spaces.MayStartFight(FVector(30000.0, 0.0, 0.0), TOptional<FVector>(FVector(44000.0, 0.0, 0.0))));
    TestTrue(TEXT("further off, yes"), Spaces.MayStartFight(FVector(30000.0, 0.0, 0.0), TOptional<FVector>(FVector(46000.0, 0.0, 0.0))));

    Spaces.Tick(29.0f);
    TestTrue(TEXT("still a fight after 29 s"), Spaces.IsInside(FVector::ZeroVector));
    Spaces.Tick(2.0f);
    TestFalse(TEXT("over after 30"), Spaces.HasAny());

    // More fighters than spaces: every one of them is still covered.
    for (int32 Index = 0; Index < 24; ++Index)
    {
        Spaces.NoteFighter(FName(TEXT("fighter"), Index + 1), FVector(Index * 3000.0, 0.0, 0.0));
    }
    TestTrue(TEXT("sixteen at most"), Spaces.GetSpaces().Num() <= FTNWKCombatSpaces::MaxSpaces);
    for (int32 Index = 0; Index < 24; ++Index)
    {
        TestTrue(TEXT("each fighter inside"), Spaces.IsInside(FVector(Index * 3000.0, 0.0, 0.0)));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKArchiePathTest, "TNWK.AI.Archie.PathFilter", TNWK_COMPANION_TEST_FLAGS)
bool FTNWKArchiePathTest::RunTest(const FString& Parameters)
{
    FTNWKCombatSpaces Spaces;
    Spaces.NoteShot(FVector(0.0, 0.0, 0.0), FVector(1.0, 0.0, 0.0));
    const FVector Across[] = { FVector(8000.0, -3000.0, 0.0), FVector(8000.0, 3000.0, 0.0) };
    const FVector Round[] = { FVector(-900.0, -3000.0, 0.0), FVector(-900.0, 3000.0, 0.0) };
    TestFalse(TEXT("not across a line of fire"), Spaces.MayWalk(TEXT("archie"), Across));
    TestTrue(TEXT("round behind it"), Spaces.MayWalk(TEXT("archie"), Round));
    TestTrue(TEXT("a grown-up may"), Spaces.MayWalk(TEXT("june"), Across));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKArchieEvacuationTest, "TNWK.AI.Archie.Evacuation", TNWK_COMPANION_TEST_FLAGS)
bool FTNWKArchieEvacuationTest::RunTest(const FString& Parameters)
{
    FTNWKCombatSpaces Spaces;
    Spaces.NoteFighter(TEXT("a"), FVector::ZeroVector);
    const FVector Child(5000.0, 0.0, 0.0);
    const FVector Adults[] = { FVector(5000.0, 9000.0, 0.0), FVector(5200.0, 300.0, 0.0) };

    const FTNWKEvacuation Open = Spaces.PlanEvacuation(Child, Adults);
    TestTrue(TEXT("there is a way out"), Open.bReachable);
    TestTrue(TEXT("with the nearest adult"), Open.Guardian == 1);
    TestTrue(TEXT("in ten seconds"), Open.Seconds <= FTNWKCombatSpaces::EvacuateSeconds);
    TestTrue(TEXT("clear of the fight"), Spaces.DistanceTo(Open.Destination) > FTNWKCombatSpaces::ChildAlarm);
    TestFalse(TEXT("never alone"), Spaces.PlanEvacuation(Child, TConstArrayView<FVector>()).bReachable);

    TestFalse(TEXT("too deep in it to get out"), Spaces.PlanEvacuation(FVector::ZeroVector, MakeArrayView(Adults + 1, 1)).bReachable);
    Spaces.AddShelter(FVector(4000.0, 0.0, 0.0), 350.0);
    const FTNWKEvacuation Room = Spaces.PlanEvacuation(Child, Adults);
    TestTrue(TEXT("a room with a door, when near"), Room.bReachable && Room.bShelter);
    return true;
}

#undef TNWK_COMPANION_TEST_FLAGS

#endif // WITH_DEV_AUTOMATION_TESTS

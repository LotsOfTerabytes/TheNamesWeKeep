// The Names We Keep: an unofficial fan concept. Original work.
// US-AI-04 automation tests: seasons and herd sizes, nothing appearing in view, gunshots, flocks lifting together,
// predators and horses, exclusions, tiers, someone sitting still, kills, determinism and no allocation per frame.
// No world: the simulation runs on a flat plane.

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DailyLife/Tests/TNWKDailyLifeTestSupport.h"
#include "Misc/AutomationTest.h"
#include "Wildlife/TNWKWildlifeSimulation.h"
#include "Wildlife/TNWKWildlifeTable.h"

#define TNWK_WILDLIFE_TEST_FLAGS (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace
{
    class FWildFlatGround final : public ITNWKWildlifeGround
    {
    public:
        virtual bool FindGround(const FVector& At, double, double, FVector& OutGround) const override
        {
            OutGround = FVector(At.X, At.Y, 0.0);
            return true;
        }
    };

    struct FWildRig
    {
        FWildFlatGround Flat;
        FTNWKWildlifeSimulation Simulation;
        FTNWKWildlifeContext Context;

        FWildRig()
        {
            Simulation.SetGround(&Flat);
            Context.Season = ETNWKSeason::Summer;
            Context.MinuteOfDay = 7.0f * 60.0f;
            Context.ViewConeCos = FMath::Cos(FMath::DegreesToRadians(54.0));
            Context.ViewLocation = FVector(-300.0, 0.0, 170.0);
        }

        /** No spawning of its own: only the groups a test adds. */
        void Quiet()
        {
            FTNWKWildlifeSettings Settings;
            Settings.MaxGroups = 0;
            Simulation.SetSettings(Settings);
        }

        int32 Add(const TCHAR* Id, const FVector& At, int32 Count)
        {
            return Simulation.AddGroup(Simulation.FindSpecies(FName(Id)), At, Count, Context.Season);
        }

        void Run(float Seconds, float Step = 1.0f / 30.0f)
        {
            for (float Elapsed = 0.0f; Elapsed < Seconds; Elapsed += Step)
            {
                Context.PlayerLocation += Context.PlayerVelocity * Step;
                Context.ViewLocation += Context.PlayerVelocity * Step;
                Simulation.Step(Step, Context);
            }
        }

        double Nearest(int32 Group, const FVector& To) const
        {
            double Best = UE_DOUBLE_BIG_NUMBER;
            for (const FTNWKWildlifeAgent& Agent : Simulation.GetAgents())
            {
                if (Agent.Group == Group)
                {
                    Best = FMath::Min(Best, FVector::Dist2D(Agent.Position, To));
                }
            }
            return Best;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKWildlifeSeasonTest, "TNWK.Wildlife.SeasonTables", TNWK_WILDLIFE_TEST_FLAGS)

bool FTNWKWildlifeSeasonTest::RunTest(const FString& Parameters)
{
    using namespace TNWK::Wildlife;
    TArray<FTNWKWildlifeSpecies> Rows = DefaultSpecies();
    TestEqual(TEXT("The ten species of M2"), Rows.Num(), 10);
    for (const FTNWKWildlifeSpecies& Row : Rows)
    {
        for (const ETNWKSeason Season : { ETNWKSeason::Winter, ETNWKSeason::Spring, ETNWKSeason::Summer, ETNWKSeason::Autumn })
        {
            TestTrue(TEXT("Group sizes are in order"), Row.Row(Season).MinGroup <= Row.Row(Season).MaxGroup);
        }
        TestTrue(TEXT("Alert before flight"), Row.AlertRadius >= Row.FleeRadius);
    }
    const FTNWKWildlifeSpecies* Deer = Rows.FindByPredicate([](const FTNWKWildlifeSpecies& Row) { return Row.SpeciesId == FName(TEXT("mule_deer")); });
    const FTNWKWildlifeSpecies* Duck = Rows.FindByPredicate([](const FTNWKWildlifeSpecies& Row) { return Row.SpeciesId == FName(TEXT("duck")); });
    if (!TestNotNull(TEXT("Deer"), Deer) || !TestNotNull(TEXT("Ducks"), Duck))
    {
        return false;
    }
    TestTrue(TEXT("Deer herd up in December"), Deer->Winter.MinGroup > Deer->Summer.MaxGroup);
    TestTrue(TEXT("Deer move at dusk"), Presence(*Deer, ETNWKSeason::Summer, 19.0f * 60.0f, 0.0f, 1.0f) > Presence(*Deer, ETNWKSeason::Summer, 12.0f * 60.0f, 0.0f, 1.0f));
    TestTrue(TEXT("Ducks on the creek in October"), Presence(*Duck, ETNWKSeason::Autumn, 600.0f, 0.0f, 1.0f) > 0.0f);
    TestEqual(TEXT("No ducks once snow lies"), Presence(*Duck, ETNWKSeason::Autumn, 600.0f, 0.5f, 1.0f), 0.0f);
    TestEqual(TEXT("No ducks in winter"), Presence(*Duck, ETNWKSeason::Winter, 600.0f, 0.0f, 1.0f), 0.0f);

    // A summer-only row, in a full valley: none in December.
    Deer = nullptr;
    Duck = nullptr;
    Rows[2].Winter.Weight = 0.0f;
    Rows[2].Spring.Weight = 0.0f;
    Rows[2].Autumn.Weight = 0.0f;
    FWildRig Rig;
    Rig.Simulation.SetSpecies(Rows);
    Rig.Context.Season = ETNWKSeason::Winter;
    Rig.Context.MinuteOfDay = 9.0f * 60.0f;
    Rig.Context.SnowCover = 0.8f;
    Rig.Simulation.Refill(Rig.Context);
    Rig.Run(20.0f);
    TestTrue(TEXT("The winter valley is not empty"), Rig.Simulation.GetGroupCount() > 4);
    for (const FTNWKWildlifeAgent& Agent : Rig.Simulation.GetAgents())
    {
        TestTrue(TEXT("Only winter species"), Rig.Simulation.GetSpecies()[Agent.Species].Winter.Weight > 0.0f && Agent.Species != 2);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKWildlifeUnseenTest, "TNWK.Wildlife.NothingAppearsInView", TNWK_WILDLIFE_TEST_FLAGS)

bool FTNWKWildlifeUnseenTest::RunTest(const FString& Parameters)
{
    FWildRig Rig;
    Rig.Simulation.Refill(Rig.Context);
    TestTrue(TEXT("A load fills the country"), Rig.Simulation.GetGroupCount() >= 8);
    TestTrue(TEXT("Within budget"), Rig.Simulation.GetAgents().Num() <= Rig.Simulation.GetSettings().MaxAgents);

    // Ride for ten minutes, looking ahead, turning now and then.
    const auto IsSeen = [&Rig](const FTNWKWildlifeAgent& Agent)
    {
        const FVector To = Agent.Position - Rig.Context.ViewLocation;
        return To.Size() < Rig.Simulation.GetSpecies()[Agent.Species].DrawDistance
            && FVector::DotProduct(To.GetSafeNormal(), Rig.Context.ViewForward) > Rig.Context.ViewConeCos;
    };
    TMap<int32, bool> Before;
    int32 Popped = 0;
    int32 Vanished = 0;
    int32 Met = 0;
    const float Step = 1.0f / 20.0f;
    for (int32 Frame = 0; Frame < 12000; ++Frame)
    {
        Before.Reset();
        for (const FTNWKWildlifeAgent& Agent : Rig.Simulation.GetAgents())
        {
            Before.Add(Agent.Id, IsSeen(Agent));
        }
        const double Heading = 0.6 * FMath::Sin(Frame * 0.0009);
        Rig.Context.PlayerVelocity = FVector(FMath::Cos(Heading), FMath::Sin(Heading), 0.0) * 1100.0;
        Rig.Context.bPlayerMounted = true;
        Rig.Context.ViewForward = Rig.Context.PlayerVelocity.GetSafeNormal();
        Rig.Run(Step * 0.5f, Step);
        for (const FTNWKWildlifeAgent& Agent : Rig.Simulation.GetAgents())
        {
            if (!Before.Contains(Agent.Id))
            {
                Popped += IsSeen(Agent) ? 1 : 0;
            }
            else
            {
                Before.Remove(Agent.Id);
            }
            Met += Agent.DistanceToPlayer < 6000.0f ? 1 : 0;
        }
        for (const TPair<int32, bool>& Gone : Before)
        {
            Vanished += Gone.Value ? 1 : 0;
        }
    }
    TestEqual(TEXT("Animals that appeared in view"), Popped, 0);
    TestEqual(TEXT("Animals that vanished in view"), Vanished, 0);
    TestTrue(TEXT("A long ride meets animals close by"), Met > 200);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKWildlifeGunshotTest, "TNWK.Wildlife.GunshotAndFlock", TNWK_WILDLIFE_TEST_FLAGS)

bool FTNWKWildlifeGunshotTest::RunTest(const FString& Parameters)
{
    FWildRig Rig;
    Rig.Quiet();
    Rig.Context.PlayerLocation = FVector(-16000.0, 0.0, 0.0);
    const int32 Deer = Rig.Add(TEXT("mule_deer"), FVector(9000.0, 0.0, 0.0), 5);
    const int32 Crows = Rig.Add(TEXT("crow"), FVector(0.0, 11000.0, 0.0), 14);
    const int32 Far = Rig.Add(TEXT("pronghorn"), FVector(0.0, -34000.0, 0.0), 6);
    Rig.Run(1.0f);
    const double DeerWas = Rig.Nearest(Deer, FVector::ZeroVector);
    Rig.Simulation.ReportNoise(ETNWKWildlifeNoise::Gunshot, FVector::ZeroVector);

    int32 TookOff = 0;
    int32 FirstUp = INDEX_NONE;
    int32 LastUp = INDEX_NONE;
    for (int32 Frame = 0; Frame < 30; ++Frame)
    {
        Rig.Run(1.0f / 60.0f);
        for (const FTNWKWildlifeEvent& Event : Rig.Simulation.GetEvents())
        {
            TookOff += Event.Kind == ETNWKWildlifeEventKind::TookOff ? 1 : 0;
        }
        int32 Up = 0;
        for (const FTNWKWildlifeAgent& Agent : Rig.Simulation.GetAgents())
        {
            Up += Agent.Group == Crows && Agent.bAirborne ? 1 : 0;
        }
        if (Up > 0 && FirstUp == INDEX_NONE) { FirstUp = Frame; }
        if (Up == 14 && LastUp == INDEX_NONE) { LastUp = Frame; }
    }
    TestEqual(TEXT("One take-off for the whole flock"), TookOff, 1);
    TestTrue(TEXT("The flock is up together, within half a second"), FirstUp != INDEX_NONE && LastUp != INDEX_NONE && LastUp - FirstUp <= 15);
    for (const FTNWKWildlifeAgent& Agent : Rig.Simulation.GetAgents())
    {
        if (Agent.Group == Deer)
        {
            TestTrue(TEXT("Every deer is running within a second"), Agent.State == ETNWKWildlifeState::Fleeing);
        }
        if (Agent.Group == Far)
        {
            TestTrue(TEXT("Beyond 150 m nobody runs"), Agent.State != ETNWKWildlifeState::Fleeing);
        }
    }
    Rig.Run(5.0f);
    TestTrue(TEXT("Away from the sound"), Rig.Nearest(Deer, FVector::ZeroVector) > DeerWas + 2500.0);
    int32 Down = 0;
    for (int32 Second = 0; Second < 60 && Down < 14; ++Second)
    {
        // Stay in earshot, or they are forgotten.
        Rig.Context.PlayerLocation = Rig.Simulation.GetGroups()[Crows].Centroid - FVector(15000.0, 0.0, 0.0);
        Rig.Context.PlayerLocation.Z = 0.0;
        Rig.Run(1.0f);
        Down = 0;
        for (const FTNWKWildlifeAgent& Agent : Rig.Simulation.GetAgents())
        {
            Down += Agent.Group == Crows && !Agent.bAirborne ? 1 : 0;
        }
    }
    TestEqual(TEXT("The crows come down again"), Down, 14);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKWildlifePredatorTest, "TNWK.Wildlife.PredatorAndHorse", TNWK_WILDLIFE_TEST_FLAGS)

bool FTNWKWildlifePredatorTest::RunTest(const FString& Parameters)
{
    for (const TCHAR* Id : { TEXT("coyote"), TEXT("mountain_lion") })
    {
        FWildRig Rig;
        Rig.Quiet();
        Rig.Context.bHorse = true;
        Rig.Context.bPlayerMounted = true;
        const int32 Group = Rig.Add(Id, FVector(2800.0, 0.0, 0.0), 1);
        bool bFrightened = false;
        double Closest = UE_DOUBLE_BIG_NUMBER;
        for (int32 Frame = 0; Frame < 300; ++Frame)
        {
            Rig.Run(1.0f / 60.0f);
            for (const FTNWKWildlifeEvent& Event : Rig.Simulation.GetEvents())
            {
                bFrightened |= Event.Kind == ETNWKWildlifeEventKind::PredatorNearHorse;
            }
            if (Rig.Simulation.GetGroups()[Group].bActive)
            {
                Closest = FMath::Min(Closest, Rig.Nearest(Group, FVector::ZeroVector));
            }
        }
        TestTrue(FString::Printf(TEXT("The horse is told about the %s"), Id), bFrightened);
        TestTrue(TEXT("It never comes for the rider"), Closest > 2500.0);
        const bool bGone = !Rig.Simulation.GetGroups()[Group].bActive || Rig.Nearest(Group, FVector::ZeroVector) > 6000.0;
        TestTrue(TEXT("It has gone within ten seconds"), bGone);
    }

    // Left alone with deer, a coyote follows them, and they run.
    FWildRig Rig;
    Rig.Quiet();
    Rig.Context.PlayerLocation = FVector(-12000.0, 0.0, 0.0);
    const int32 Deer = Rig.Add(TEXT("mule_deer"), FVector::ZeroVector, 4);
    Rig.Add(TEXT("coyote"), FVector(8000.0, 0.0, 0.0), 1);
    bool bStalked = false;
    bool bRan = false;
    for (int32 Second = 0; Second < 400 && !bRan; ++Second)
    {
        Rig.Run(1.0f);
        for (const FTNWKWildlifeGroup& Each : Rig.Simulation.GetGroups())
        {
            bStalked |= Each.bActive && Each.State == ETNWKWildlifeState::Stalking;
        }
        bRan = Rig.Simulation.GetGroups()[Deer].State == ETNWKWildlifeState::Fleeing;
    }
    TestTrue(TEXT("The coyote stalks"), bStalked);
    TestTrue(TEXT("The deer run from it"), bRan);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKWildlifeExclusionTest, "TNWK.Wildlife.SceneExclusion", TNWK_WILDLIFE_TEST_FLAGS)

bool FTNWKWildlifeExclusionTest::RunTest(const FString& Parameters)
{
    FWildRig Rig;
    FTNWKWildlifeExclusion Mercy;
    Mercy.Id = TEXT("mercy");
    Mercy.Radius = 5000.0;
    Rig.Simulation.SetExclusion(Mercy);
    Rig.Simulation.Refill(Rig.Context);
    int32 Inside = 0;
    FRandomStream Places(7);
    for (int32 Scene = 0; Scene < 1000; ++Scene)
    {
        // A scene starts somewhere near, under cover, over whatever is there.
        FTNWKWildlifeExclusion Stage;
        Stage.Id = TEXT("scene");
        Stage.Centre = FVector(Places.FRandRange(-20000.0, 20000.0), Places.FRandRange(-20000.0, 20000.0), 0.0);
        Stage.Radius = Places.FRandRange(1500.0, 6000.0);
        Rig.Simulation.SetExclusion(Stage);
        if (Scene % 5 == 0)
        {
            Rig.Simulation.ReportNoise(ETNWKWildlifeNoise::Gunshot, Stage.Centre + FVector(9000.0, 0.0, 0.0));
        }
        for (int32 Frame = 0; Frame < 15; ++Frame)
        {
            Rig.Simulation.Step(0.1f, Rig.Context);
            for (const FTNWKWildlifeAgent& Agent : Rig.Simulation.GetAgents())
            {
                Inside += Rig.Simulation.IsExcluded(Agent.Position, Agent.Position.Z - Agent.GroundZ) ? 1 : 0;
            }
        }
    }
    TestEqual(TEXT("Animals inside a scene or Mercy across 1,000 starts"), Inside, 0);
    TestTrue(TEXT("And the valley is still alive"), Rig.Simulation.GetGroupCount() > 4);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKWildlifeTierTest, "TNWK.Wildlife.Tiers", TNWK_WILDLIFE_TEST_FLAGS)

bool FTNWKWildlifeTierTest::RunTest(const FString& Parameters)
{
    FWildRig Rig;
    Rig.Quiet();
    for (int32 Index = 0; Index < 20; ++Index)
    {
        const double Angle = Index * 0.7;
        Rig.Add(TEXT("crow"), FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0) * (8000.0 + 1800.0 * Index), 10);
    }
    TestEqual(TEXT("200 animals"), Rig.Simulation.GetAgents().Num(), 200);
    Rig.Run(1.0f);
    const auto Count = [&Rig](ETNWKWildlifeTier Tier)
    {
        int32 Result = 0;
        for (const FTNWKWildlifeAgent& Agent : Rig.Simulation.GetAgents())
        {
            Result += Agent.Tier == Tier ? 1 : 0;
        }
        return Result;
    };
    TestEqual(TEXT("Twelve at full behaviour, no more"), Count(ETNWKWildlifeTier::Near), 12);
    Rig.Context.bCombat = true;
    Rig.Run(0.5f);
    for (const FTNWKWildlifeAgent& Agent : Rig.Simulation.GetAgents())
    {
        if (Agent.Position.Size2D() < 14000.0)
        {
            TestTrue(TEXT("Near a fight, the far tier"), Agent.Tier == ETNWKWildlifeTier::Far);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKWildlifePatienceTest, "TNWK.Wildlife.SittingStill", TNWK_WILDLIFE_TEST_FLAGS)

bool FTNWKWildlifePatienceTest::RunTest(const FString& Parameters)
{
    FWildRig Rig;
    Rig.Quiet();
    // Walk up until heads come up. Then sit.
    const int32 Deer = Rig.Add(TEXT("mule_deer"), FVector(8500.0, 0.0, 0.0), 3);
    Rig.Context.PlayerVelocity = FVector(150.0, 0.0, 0.0);
    bool bWatched = false;
    for (int32 Tick = 0; Tick < 400 && !bWatched; ++Tick)
    {
        Rig.Run(0.1f);
        bWatched = Rig.Simulation.GetGroups()[Deer].State == ETNWKWildlifeState::Alert;
    }
    TestTrue(TEXT("They look up before they run"), bWatched);
    Rig.Context.PlayerVelocity = FVector::ZeroVector;
    Rig.Run(25.0f);
    TestTrue(TEXT("Sit still and they do not run"), Rig.Simulation.GetGroups()[Deer].State != ETNWKWildlifeState::Fleeing);
    TestTrue(TEXT("They go back to their business"), Rig.Simulation.GetGroups()[Deer].State != ETNWKWildlifeState::Alert);

    // Ride straight at them instead.
    Rig.Context.bPlayerMounted = true;
    const FVector To = Rig.Simulation.GetGroups()[Deer].Centroid - Rig.Context.PlayerLocation;
    Rig.Context.PlayerVelocity = To.GetSafeNormal2D() * 1100.0;
    bool bRan = false;
    for (int32 Tick = 0; Tick < 100 && !bRan; ++Tick)
    {
        Rig.Run(0.1f);
        bRan = Rig.Simulation.GetGroups()[Deer].State == ETNWKWildlifeState::Fleeing;
    }
    TestTrue(TEXT("A gallop sends them off"), bRan);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKWildlifeKillTest, "TNWK.Wildlife.CleanDeath", TNWK_WILDLIFE_TEST_FLAGS)

bool FTNWKWildlifeKillTest::RunTest(const FString& Parameters)
{
    FWildRig Rig;
    Rig.Quiet();
    Rig.Context.PlayerLocation = FVector(-20000.0, 0.0, 0.0);
    const int32 Deer = Rig.Add(TEXT("mule_deer"), FVector::ZeroVector, 1);
    Rig.Simulation.Step(0.03f, Rig.Context);
    const FVector Aim = Rig.Simulation.GetAgents()[0].Position + FVector(0.0, 0.0, 70.0);
    const int32 Hit = Rig.Simulation.FindOnLine(Aim - FVector(9000.0, 0.0, 0.0), Aim + FVector(9000.0, 0.0, 0.0));
    TestEqual(TEXT("The line finds it"), Hit, Rig.Simulation.GetAgents()[0].Id);
    TestTrue(TEXT("It falls"), Rig.Simulation.Down(Hit));
    TestFalse(TEXT("Once"), Rig.Simulation.Down(Hit));
    Rig.Run(3.0f);
    TestTrue(TEXT("And lies still, in one clean movement under three seconds"), Rig.Simulation.GetAgents()[0].State == ETNWKWildlifeState::Dead);
    TestEqual(TEXT("The place is remembered"), Rig.Simulation.GetKills().Num(), 1);
    TestTrue(TEXT("The group is still there to be found"), Rig.Simulation.GetGroups()[Deer].bActive);
    Rig.Run(FTNWKWildlifeSimulation::KillMemorySeconds + 1.0f, 0.1f);
    TestEqual(TEXT("For a game hour"), Rig.Simulation.GetKills().Num(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKWildlifeDeterminismTest, "TNWK.Wildlife.Deterministic", TNWK_WILDLIFE_TEST_FLAGS)

bool FTNWKWildlifeDeterminismTest::RunTest(const FString& Parameters)
{
    uint32 Hashes[2] = {};
    for (uint32& Hash : Hashes)
    {
        FWildRig Rig;
        FTNWKWildlifeArea Pool;
        Pool.Kind = ETNWKWildlifeHabitat::Pool;
        Pool.Centre = FVector(12000.0, 9000.0, -40.0);
        Pool.Radius = 1800.0;
        Rig.Simulation.AddArea(Pool);
        Rig.Simulation.Refill(Rig.Context);
        Rig.Context.PlayerVelocity = FVector(700.0, 300.0, 0.0);
        Rig.Run(90.0f);
        Hash = Rig.Simulation.Hash();
        TestTrue(TEXT("Animals to compare"), Rig.Simulation.GetAgents().Num() > 10);
        for (const FTNWKWildlifeAgent& Agent : Rig.Simulation.GetAgents())
        {
            TestFalse(TEXT("Positions stay finite"), Agent.Position.ContainsNaN());
        }
    }
    TestTrue(TEXT("The same history gives the same animals"), Hashes[0] == Hashes[1]);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKWildlifeNoAllocationTest, "TNWK.Wildlife.NoAllocationPerStep", TNWK_WILDLIFE_TEST_FLAGS)

bool FTNWKWildlifeNoAllocationTest::RunTest(const FString& Parameters)
{
    FWildRig Rig;
    Rig.Simulation.Refill(Rig.Context);
    Rig.Context.PlayerVelocity = FVector(1100.0, 0.0, 0.0);
    Rig.Run(20.0f);
    const SIZE_T Before = Rig.Simulation.GetAllocatedBytes();
    TNWK::DailyLife::Tests::FAllocationWindow Window;
    Window.Begin();
    Rig.Run(60.0f);
    const int32 Allocations = Window.End();
    TestEqual(TEXT("The heap does not grow"), static_cast<int64>(Rig.Simulation.GetAllocatedBytes()), static_cast<int64>(Before));
    if (Window.Live())
    {
        TestEqual(TEXT("No allocation in a minute's gallop"), Allocations, 0);
    }
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

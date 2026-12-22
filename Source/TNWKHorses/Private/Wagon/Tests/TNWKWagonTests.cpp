#include "Horse/TNWKHorse.h"
#include "Horse/TNWKHorseSteering.h"
#include "Wagon/TNWKWagon.h"
#include "Wagon/TNWKWagonDriveComponent.h"
#include "Wagon/TNWKWagonLoad.h"
#include "Wagon/TNWKWagonRig.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Horse/Tests/TNWKHorseTestWorld.h"
#include "Misc/AutomationTest.h"

namespace TNWKWagonTests
{
    constexpr EAutomationTestFlags Flags =
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter;

    ATNWKWagon* SpawnWagon(FTNWKHorseTestWorld& Test, const FVector& Location, float Yaw)
    {
        FActorSpawnParameters Always;
        Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        return Test.World->SpawnActor<ATNWKWagon>(Location, FRotator(0.0, Yaw, 0.0), Always);
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKWagonRigTest, "TNWK.Wagons.Rig", TNWKWagonTests::Flags)

bool FTNWKWagonRigTest::RunTest(const FString& Parameters)
{
    const FTNWKWagonShape Pair;
    const FTNWKWagonShape Four = FTNWKWagonShape::FourHorseFreight();

    // Weight, hill, snow and hands set the pace.
    FTNWKWagonBurden Flat;
    FTNWKWagonBurden Loaded;
    Loaded.LoadKg = 1800.0f;
    FTNWKWagonBurden Climb = Loaded;
    Climb.GradeDegrees = 6.84f; // 12%
    FTNWKWagonBurden Descent = Loaded;
    Descent.GradeDegrees = -6.84f;
    FTNWKWagonBurden Drifts = Loaded;
    Drifts.SnowAmount = 1.0f;
    TestTrue(TEXT("An empty wagon trots"), FTNWKWagonRig::SpeedForBurden(Pair, Flat) > 3.5f);
    TestTrue(TEXT("Four horses pull more than two"), FTNWKWagonRig::SpeedForBurden(Four, Loaded) > FTNWKWagonRig::SpeedForBurden(Pair, Loaded));
    TestTrue(TEXT("A loaded climb is a walk"), FTNWKWagonRig::SpeedForBurden(Four, Climb) < 2.0f && FTNWKWagonRig::SpeedForBurden(Four, Climb) > 0.4f);
    TestTrue(TEXT("Loaded, they are held in downhill"), FTNWKWagonRig::SpeedForBurden(Four, Descent) < 2.2f);
    TestTrue(TEXT("Snow slows them but does not stop them"), FTNWKWagonRig::SpeedForBurden(Four, Drifts) < 2.5f && FTNWKWagonRig::SpeedForBurden(Four, Drifts) > 1.0f);

    // Full lock: the front axle runs the circle its geometry says, at any frame rate.
    const float Radius = FTNWKWagonRig::TurningRadiusMetres(Pair);
    for (const float Step : { 1.0f / 20.0f, 1.0f / 60.0f })
    {
        FTNWKWagonRig Rig;
        FVector Location = FVector::ZeroVector;
        float Yaw = 0.0f;
        FTNWKWagonCommand Command;
        Command.SpeedMetresPerSecond = 1.5f;
        FBox Ring(ForceInit);
        for (float Time = 0.0f; Time < 25.0f; Time += Step)
        {
            Command.HeadingYaw = Yaw + 90.0f;
            Rig.Advance(Pair, Flat, Command, Step, Location, Yaw);
            if (Time > 8.0f)
            {
                Ring += Location + FRotator(0.0f, Yaw, 0.0f).Vector() * (Pair.WheelbaseCm * 0.5);
            }
        }
        const float Ran = static_cast<float>(Ring.GetSize().X / 200.0) + Pair.TrackCm / 200.0f;
        TestTrue(FString::Printf(TEXT("Turning radius %.2f m, geometry says %.2f"), Ran, Radius), FMath::Abs(Ran - Radius) < 0.15f);
        TestTrue(TEXT("The axle keeps to its lock"), FMath::Abs(Rig.GetPoleAngle()) <= Pair.FullLockDegrees + 0.01f);
    }

    // Standing straight, the pair is where the greybox wagon draws it.
    FTNWKWagonRig Straight;
    FVector Left;
    FVector Right;
    float TeamYaw = 0.0f;
    Straight.TeamPlace(Pair, 0, FVector::ZeroVector, 0.0f, Left, TeamYaw);
    Straight.TeamPlace(Pair, 1, FVector::ZeroVector, 0.0f, Right, TeamYaw);
    TestTrue(TEXT("The pair stands either side of the pole"), Left.Equals(FVector(290.0, -48.0, 0.0), 0.1) && Right.Equals(FVector(290.0, 48.0, 0.0), 0.1));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKWagonLoadoutTest, "TNWK.Wagons.Loadout", TNWKWagonTests::Flags)

bool FTNWKWagonLoadoutTest::RunTest(const FString& Parameters)
{
    // US-HOR-03 criterion 3: readiness.seats is 12 with nothing repaired and 20 with two wagons repaired.
    for (const int32 Seats : { 12, 16, 20, 48 })
    {
        const TArray<FTNWKWagonShare> Shares = FTNWKConvoyPlan::Make(Seats, 3, Seats > 20 ? 6 : 2);
        int32 SeatSum = 0;
        int32 CargoSum = 0;
        for (const FTNWKWagonShare& Share : Shares)
        {
            SeatSum += Share.Seats;
            CargoSum += Share.CargoSlots;
        }
        TestEqual(TEXT("Exactly the seats the story counts"), SeatSum, Seats);
        TestEqual(TEXT("Exactly the cargo slots"), CargoSum, 3);
    }

    TArray<FName> Roster;
    for (int32 Index = 0; Index < 12; ++Index)
    {
        Roster.Add(FName(*FString::Printf(TEXT("resident_%d"), Index)));
    }
    FTNWKConvoyLoad Load;
    Load.Begin(FTNWKConvoyPlan::Make(12, 1, 2), Roster);
    TestFalse(TEXT("No furniture before people"), Load.LoadCargo(TEXT("tools"), 0));
    for (int32 Index = 0; Index < 11; ++Index)
    {
        TestTrue(TEXT("There is a seat"), Load.Board(Roster[Index], Index / 6) != INDEX_NONE);
    }
    TestEqual(TEXT("Nobody sits twice"), Load.Board(Roster[0], 1), static_cast<int32>(INDEX_NONE));
    TestFalse(TEXT("Not while one is left standing"), Load.LoadCargo(TEXT("tools"), 0));
    TestTrue(TEXT("The last seat"), Load.Board(Roster[11], 1) != INDEX_NONE);
    TestTrue(TEXT("Everyone fits at the lowest readiness"), Load.IsEveryoneSeated());
    TestTrue(TEXT("Now the tools"), Load.LoadCargo(TEXT("tools"), 0));
    TestFalse(TEXT("One slot is one slot"), Load.LoadCargo(TEXT("provisions"), 0));
    TestEqual(TEXT("Weight"), Load.LoadKg(0), 6.0f * FTNWKConvoyLoad::PersonKg + FTNWKConvoyLoad::CargoSlotKg, 0.1f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKWagonRoadTest, "TNWK.Wagons.Road", TNWKWagonTests::Flags)

bool FTNWKWagonRoadTest::RunTest(const FString& Parameters)
{
    using namespace TNWKWagonTests;
    FTNWKHorseTestWorld Test;

    // A winding road, a real pair in the traces.
    TArray<FVector> Bends;
    for (int32 Index = 0; Index <= 40; ++Index)
    {
        Bends.Add(FVector(Index * 250.0, 900.0 * FMath::Sin(Index * 0.22), 0.0));
    }
    FTNWKRoadPath Path;
    Path.SetPoints(Bends);
    ATNWKWagon* Wagon = SpawnWagon(Test, FVector(0.0, 0.0, 0.0), 40.0f);
    if (!TestNotNull(TEXT("A wagon"), Wagon))
    {
        return false;
    }
    ATNWKHorse* Near = Test.World->SpawnActor<ATNWKHorse>(FVector(0.0, -3000.0, 98.0), FRotator::ZeroRotator);
    UTNWKWagonDriveComponent* Drive = Wagon->GetDrive();
    Drive->Hitch(Near, 0);
    Drive->SetRoad(Bends);
    Drive->SetTargetSpeed(400.0f);
    float WorstOff = 0.0f;
    float WorstJerk = 0.0f;
    FVector Was = Wagon->GetActorLocation();
    FVector Moved = FVector::ZeroVector;
    for (float Time = 0.0f; Time < 60.0f; Time += FTNWKHorseTestWorld::Step)
    {
        Test.Tick();
        const FVector Now = Wagon->GetActorLocation();
        if (Time > 3.0f)
        {
            const float Metres = Path.Nearest(Now, 0.0f, Path.LengthMetres());
            WorstOff = FMath::Max(WorstOff, static_cast<float>(FVector::Dist2D(Now, Path.PointAt(Metres)) / 100.0));
            WorstJerk = FMath::Max(WorstJerk, static_cast<float>((Now - Was - Moved).Size()));
        }
        Moved = Now - Was;
        Was = Now;
    }
    TestTrue(FString::Printf(TEXT("Keeps to the road (%.2f m off at worst)"), WorstOff), WorstOff < 0.6f);
    TestTrue(FString::Printf(TEXT("Rolls smoothly (%.2f cm)"), WorstJerk), WorstJerk < 1.0f);
    TestTrue(TEXT("Stops at the road's end"), Drive->GetSpeed() == 0.0f && Drive->GetRoadLength() - Drive->GetRoadMetres() < 0.3f);
    TestTrue(TEXT("Its horse came with it"), Near && FVector::Dist2D(Near->GetActorLocation(), Wagon->GetActorLocation()) < 350.0);
    Drive->Unhitch();
    TestTrue(TEXT("And is let go"), Near && !Near->IsInHarness());

    // Something stands in the way: the team stops short, and goes on when it is gone.
    ATNWKWagon* Second = SpawnWagon(Test, FVector(0.0, 9000.0, 0.0), 0.0f);
    AActor* Log = Test.AddBox(FVector(3000.0, 9000.0, 100.0), FVector(50.0, 300.0, 100.0));
    Second->GetDrive()->SetTargetSpeed(400.0f);
    Test.Run(14.0f);
    TestTrue(TEXT("Held up short of it"), Second->GetDrive()->IsHeldUp() && Second->GetDrive()->GetLeadLocation().X < 2950.0);
    TestTrue(TEXT("But up to it"), Second->GetDrive()->GetLeadLocation().X > 2500.0);
    Log->Destroy();
    Test.Run(4.0f);
    TestTrue(TEXT("Then on"), Second->GetDrive()->GetLeadLocation().X > 3000.0);

    // A 12% hill, four horses, loaded: up at a walk, nose up, wheels on the ground.
    Test.AddBox(FVector(6000.0, 20000.0, 0.0), FVector(6000.0, 1000.0, 50.0), FRotator(6.84, 0.0, 0.0));
    ATNWKWagon* Heavy = SpawnWagon(Test, FVector(6000.0, 20000.0, 55.0), 0.0f);
    Heavy->GetDrive()->Shape = FTNWKWagonShape::FourHorseFreight();
    Heavy->GetDrive()->SetLoadKg(1800.0f);
    Heavy->GetDrive()->SetTargetSpeed(400.0f);
    Test.Run(8.0f);
    const float Speed = Heavy->GetDrive()->GetSpeed();
    TestTrue(FString::Printf(TEXT("Climbs at a walk (%.0f cm/s)"), Speed), Speed > 40.0f && Speed < 200.0f);
    TestTrue(TEXT("Nose up the hill"), FMath::Abs(Heavy->GetActorRotation().Pitch - 6.84) < 0.5);
    const FVector There = Heavy->GetActorLocation();
    const double Surface = (There.X - 6000.0) * FMath::Tan(FMath::DegreesToRadians(6.84)) + 50.0 / FMath::Cos(FMath::DegreesToRadians(6.84));
    TestTrue(FString::Printf(TEXT("On the ground (%.1f cm off)"), There.Z - Surface), FMath::Abs(There.Z - Surface) < 2.0);

    // Keeping a rider company, with no road at all.
    ATNWKHorse* Beside = Test.World->SpawnActor<ATNWKHorse>(FVector(0.0, 30300.0, 98.0), FRotator::ZeroRotator);
    ATNWKWagon* Escort = SpawnWagon(Test, FVector(0.0, 30000.0, 0.0), 0.0f);
    Escort->GetDrive()->SetEscort(Beside, 1.0f);
    float Furthest = 0.0f;
    for (const float Pace : { 0.2f, 0.5f, 0.2f, 0.0f })
    {
        Beside->SetHeadingIntent(0.0f, Pace);
        for (float Time = 0.0f; Time < 8.0f; Time += FTNWKHorseTestWorld::Step)
        {
            Test.Tick();
            Furthest = FMath::Max(Furthest, static_cast<float>(FVector::Dist2D(Beside->GetActorLocation(), Escort->GetActorLocation()) / 100.0));
        }
    }
    TestTrue(FString::Printf(TEXT("Always near enough to talk (%.1f m)"), Furthest), Furthest < 12.0f);
    TestTrue(TEXT("It waits when they do"), Escort->GetDrive()->GetSpeed() == 0.0f);
    return true;
}
#endif

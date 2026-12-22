#include "Behaviour/TNWKHorseBehaviourComponent.h"
#include "Behaviour/TNWKHorseNavigator.h"
#include "Behaviour/TNWKHorseSenses.h"
#include "Behaviour/TNWKHorseTemper.h"
#include "Behaviour/TNWKRideFormation.h"
#include "Horse/TNWKHorse.h"
#include "Horse/TNWKHorseSteering.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Horse/Tests/TNWKHorseTestWorld.h"
#include "Misc/AutomationTest.h"

namespace TNWKHorseBehaviourTests
{
    constexpr EAutomationTestFlags Flags =
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter;

    ATNWKHorse* SpawnHorse(FTNWKHorseTestWorld& Test, const FVector& Feet, float Yaw, float Bond = 0.3f)
    {
        FActorSpawnParameters Always;
        Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        ATNWKHorse* Horse = Test.World->SpawnActor<ATNWKHorse>(Feet + FVector(0.0, 0.0, 98.0), FRotator(0.0, Yaw, 0.0), Always);
        if (Horse)
        {
            Horse->AddBond(Bond - Horse->GetBond());
            Horse->GetBehaviour()->SeedSpirit(7);
        }
        return Horse;
    }

    UTNWKHorseStimulusSource* AddSource(AActor& Owner, ETNWKHorseStimulus Kind, float Strength, float RangeMetres)
    {
        UTNWKHorseStimulusSource* Source = NewObject<UTNWKHorseStimulusSource>(&Owner);
        Source->Kind = Kind;
        Source->Strength = Strength;
        Source->RangeMetres = RangeMetres;
        Source->SetupAttachment(Owner.GetRootComponent());
        Source->RegisterComponent();
        return Source;
    }

    float Apart(const AActor& A, const AActor& B)
    {
        return static_cast<float>(FVector::Dist2D(A.GetActorLocation(), B.GetActorLocation()) / 100.0);
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKHorseBondTest, "TNWK.Horses.Bond", TNWKHorseBehaviourTests::Flags)

bool FTNWKHorseBondTest::RunTest(const FString& Parameters)
{
    using namespace TNWKHorseBehaviourTests;

    // US-HOR-02 criterion 1: how far a whistle reaches.
    TestTrue(TEXT("Bond 0.2 comes from at most 100 m"), FTNWKHorseTemper::WhistleRangeMetres(0.2f) <= 100.0f);
    TestTrue(TEXT("Bond 0.9 comes from at least 250 m"), FTNWKHorseTemper::WhistleRangeMetres(0.9f) >= 250.0f);
    TestTrue(TEXT("A trusting horse answers sooner"), FTNWKHorseTemper::ResponseSeconds(0.9f) < FTNWKHorseTemper::ResponseSeconds(0.2f));

    // Care helps, and cannot be ground out by repeating it.
    const float First = FTNWKHorseTemper::BondGain(ETNWKHorseCare::Groom, 0.3f, 1.0e6f);
    TestTrue(TEXT("Grooming helps"), First > 0.0f);
    TestTrue(TEXT("Grooming again at once hardly does"), FTNWKHorseTemper::BondGain(ETNWKHorseCare::Groom, 0.3f, 5.0f) < First * 0.1f);

    // One pistol shot at 20 m, ten different moments each. The high-bond horse holds, the low-bond one shies.
    int32 Held = 0;
    int32 Shied = 0;
    FRandomStream Spirit(1903);
    for (int32 Trial = 0; Trial < 10; ++Trial)
    {
        const float Mood = Spirit.GetFraction() * 2.0f - 1.0f;
        const float Reaching = FTNWKHorseTemper::Reaching(0.8f, 20.0f, 60.0f);
        FTNWKHorseFright Steady;
        FTNWKHorseFright Green;
        const ETNWKHorseMood SteadyDid = Steady.Startle(Reaching, FTNWKHorseTemper::NerveAgainst(0.9f, false, Mood));
        const ETNWKHorseMood GreenDid = Green.Startle(Reaching, FTNWKHorseTemper::NerveAgainst(0.2f, false, Mood));
        Held += SteadyDid == ETNWKHorseMood::Settled || SteadyDid == ETNWKHorseMood::Alert ? 1 : 0;
        Shied += GreenDid == ETNWKHorseMood::Shying || GreenDid == ETNWKHorseMood::Bolting || GreenDid == ETNWKHorseMood::Rearing ? 1 : 0;
    }
    TestTrue(FString::Printf(TEXT("High bond holds in %d of 10"), Held), Held >= 8);
    TestTrue(FString::Printf(TEXT("Low bond shies in %d of 10"), Shied), Shied >= 8);

    // In the world: the same whistle, two horses.
    FTNWKHorseTestWorld Test;
    AActor* Whistler = Test.AddBox(FVector(0.0, 0.0, 90.0), FVector(20.0, 20.0, 90.0));
    ATNWKHorse* Green = SpawnHorse(Test, FVector(12000.0, 0.0, 0.0), 0.0f, 0.2f);
    ATNWKHorse* Steady = SpawnHorse(Test, FVector(0.0, 25000.0, 0.0), 0.0f, 0.9f);
    if (!TestNotNull(TEXT("Green horse"), Green) || !TestNotNull(TEXT("Steady horse"), Steady))
    {
        return false;
    }
    Test.Run(0.3f);
    TestTrue(TEXT("120 m is too far for a horse that hardly knows them"), Green->GetBehaviour()->HearWhistle(Whistler) == ETNWKWhistleResult::NoAnswer);
    TestTrue(TEXT("250 m is not for one that does"), Steady->GetBehaviour()->HearWhistle(Whistler) == ETNWKWhistleResult::Coming);
    Test.Run(20.0f);
    TestTrue(TEXT("It is on its way"), Apart(*Steady, *Whistler) < 150.0f);
    TestTrue(TEXT("The other has not moved"), Apart(*Green, *Whistler) > 118.0f);
    Steady->GetBehaviour()->Tie();
    TestTrue(TEXT("A tied horse cannot come"), Steady->GetBehaviour()->HearWhistle(Whistler) == ETNWKWhistleResult::CannotCome);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKHorseNavigationTest, "TNWK.Horses.Navigation", TNWKHorseBehaviourTests::Flags)

bool FTNWKHorseNavigationTest::RunTest(const FString& Parameters)
{
    using namespace TNWKHorseBehaviourTests;

    // The fan: nearest clear way, and once round one side, always round that side.
    int32 Side = 0;
    float Offset = 0.0f;
    const float Open[] = { 5, 5, 5, 5, 5, 5, 5, 5, 5 };
    TestTrue(TEXT("Straight on when clear"), FTNWKHorseNavigator::ChooseWay(Open, 4.0f, Side, Offset) && Offset == 0.0f && Side == 0);
    const float LeftSooner[] = { 1, 1, 2, 1, 5, 5, 5, 5, 5 };
    TestTrue(TEXT("Takes the nearest gap"), FTNWKHorseNavigator::ChooseWay(LeftSooner, 4.0f, Side, Offset) && Offset == -50.0f && Side == -1);
    const float RightSooner[] = { 1, 5, 1, 5, 1, 5, 5, 5, 5 };
    TestTrue(TEXT("But keeps to its side"), FTNWKHorseNavigator::ChooseWay(RightSooner, 4.0f, Side, Offset) && Offset == -80.0f && Side == -1);
    const float Shut[] = { 1, 1, 1, 1, 1, 1, 1, 1, 1 };
    TestFalse(TEXT("Shut in"), FTNWKHorseNavigator::ChooseWay(Shut, 4.0f, Side, Offset));

    // Fences: low and square at a canter, yes; high, slanting, deep, roofed or at a walk, no.
    FTNWKHorseFence Fence;
    Fence.HeightMetres = 0.9f;
    Fence.DepthMetres = 0.1f;
    Fence.bClearAbove = true;
    TestTrue(TEXT("Takes a low fence"), FTNWKHorseNavigator::JumpSpeedFor(Fence, 6.0f) > 4.0f);
    TestEqual(TEXT("Not from a walk"), FTNWKHorseNavigator::JumpSpeedFor(Fence, 1.7f), 0.0f);
    FTNWKHorseFence High = Fence;
    High.HeightMetres = 1.4f;
    TestEqual(TEXT("Not a high one"), FTNWKHorseNavigator::JumpSpeedFor(High, 6.0f), 0.0f);
    FTNWKHorseFence Slant = Fence;
    Slant.SlantDegrees = 50.0f;
    TestEqual(TEXT("Not on the slant"), FTNWKHorseNavigator::JumpSpeedFor(Slant, 6.0f), 0.0f);

    // Whistled from behind a long wall, the horse walks round it and stops beside the whistler.
    FTNWKHorseTestWorld Test;
    Test.AddBox(FVector(800.0, 0.0, 100.0), FVector(20.0, 600.0, 100.0));
    AActor* Whistler = Test.AddBox(FVector(1600.0, 0.0, 90.0), FVector(20.0, 20.0, 90.0));
    ATNWKHorse* Horse = SpawnHorse(Test, FVector::ZeroVector, 0.0f);
    if (!TestNotNull(TEXT("A horse"), Horse))
    {
        return false;
    }
    Test.Run(0.3f);
    TestTrue(TEXT("Answers"), Horse->GetBehaviour()->HearWhistle(Whistler) == ETNWKWhistleResult::Coming);
    float Seconds = 0.0f;
    for (; Seconds < 45.0f && Horse->GetBehaviour()->GetTask() == ETNWKHorseTask::Come; Seconds += FTNWKHorseTestWorld::Step)
    {
        Test.Tick();
    }
    Test.Run(3.0f);
    TestTrue(FString::Printf(TEXT("Arrives round the wall (%.0f s, %.1f m off)"), Seconds, Apart(*Horse, *Whistler)), Seconds < 45.0f && Apart(*Horse, *Whistler) < 3.5f);
    const FVector ToThem = (Whistler->GetActorLocation() - Horse->GetActorLocation()).GetSafeNormal2D();
    TestTrue(TEXT("Stands with its near side to them"), FVector::DotProduct(-Horse->GetActorRightVector(), ToThem) > 0.8);

    // Ridden at a wall, it checks and stands. Ridden at a drop, it will not go over.
    ATNWKHorse* Ridden = SpawnHorse(Test, FVector(0.0, 6000.0, 0.0), 0.0f);
    Test.AddBox(FVector(6000.0, 6000.0, 150.0), FVector(50.0, 2000.0, 150.0));
    Ridden->SetHeadingIntent(0.0f, 1.0f);
    float Hardest = 0.0f;
    for (float Time = 0.0f; Time < 12.0f; Time += FTNWKHorseTestWorld::Step)
    {
        Test.Tick();
        if (Ridden->GetActorLocation().X > 5870.0)
        {
            Hardest = FMath::Max(Hardest, static_cast<float>(Ridden->GetVelocity().Size2D() / 100.0));
        }
    }
    TestTrue(TEXT("It reaches the wall"), Ridden->GetActorLocation().X > 5500.0);
    TestTrue(FString::Printf(TEXT("Without running into it (%.1f m/s)"), Hardest), Hardest < 1.5f && Ridden->GetVelocity().Size2D() < 20.0);

    Test.AddBox(FVector(0.0, -8000.0, 150.0), FVector(2000.0, 1000.0, 150.0));
    ATNWKHorse* Above = SpawnHorse(Test, FVector(0.0, -8000.0, 300.0), 0.0f);
    Above->SetHeadingIntent(0.0f, 0.7f);
    Test.Run(10.0f);
    TestTrue(TEXT("It goes to the edge"), Above->GetActorLocation().X > 1000.0);
    TestTrue(TEXT("It does not go over"), Above->GetActorLocation().Z > 350.0);

    // A fence, with and without leave to jump.
    Test.AddBox(FVector(3000.0, 12000.0, 45.0), FVector(5.0, 1000.0, 45.0));
    ATNWKHorse* Jumper = SpawnHorse(Test, FVector(0.0, 12000.0, 0.0), 0.0f);
    Jumper->SetHeadingIntent(0.0f, 0.7f);
    Test.Run(9.0f);
    TestTrue(TEXT("Without leave it stops at the fence"), Jumper->GetActorLocation().X < 3000.0);
    Jumper->SetActorLocation(FVector(0.0, 12000.0, 97.0), false, nullptr, ETeleportType::TeleportPhysics);
    Jumper->GetBehaviour()->SetJumpingAllowed(true);
    Test.Run(9.0f);
    TestTrue(FString::Printf(TEXT("With leave it is over (%.0f)"), Jumper->GetActorLocation().X), Jumper->GetActorLocation().X > 3300.0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKHorseFearTest, "TNWK.Horses.Fear", TNWKHorseBehaviourTests::Flags)

bool FTNWKHorseFearTest::RunTest(const FString& Parameters)
{
    using namespace TNWKHorseBehaviourTests;
    FTNWKHorseTestWorld Test;

    // US-HOR-02 criterion 3: a horse ridden at a building on fire refuses inside 30 m, from any direction at any bond.
    AActor* Burning = Test.AddBox(FVector(0.0, 0.0, 100.0), FVector(100.0, 100.0, 100.0));
    UTNWKHorseStimulusSource* Fire = AddSource(*Burning, ETNWKHorseStimulus::Fire, 1.0f, 80.0f);
    TArray<ATNWKHorse*> Horses;
    constexpr int32 Ways = 8;
    for (int32 Way = 0; Way < Ways; ++Way)
    {
        const float Yaw = Way * 360.0f / Ways;
        ATNWKHorse* Horse = SpawnHorse(Test, FRotator(0.0f, Yaw, 0.0f).Vector() * 7000.0, Yaw + 180.0f, Way % 2 == 0 ? 0.0f : 1.0f);
        Horse->SetHeadingIntent(Yaw + 180.0f, 1.0f);
        Horses.Add(Horse);
    }
    float Nearest = 1000.0f;
    for (float Time = 0.0f; Time < 14.0f; Time += FTNWKHorseTestWorld::Step)
    {
        Test.Tick();
        for (const ATNWKHorse* Horse : Horses)
        {
            Nearest = FMath::Min(Nearest, Apart(*Horse, *Burning));
        }
    }
    TestTrue(FString::Printf(TEXT("None goes nearer than 30 m (%.1f)"), Nearest), Nearest > 29.5f);
    for (const ATNWKHorse* Horse : Horses)
    {
        TestTrue(TEXT("It stands and refuses"), Horse->GetBehaviour()->GetMood() == ETNWKHorseMood::Balking && Apart(*Horse, *Burning) < 34.0f);
    }

    // The rider is never stuck: turned away it goes, and on a rope it goes nearer.
    Horses[0]->SetHeadingIntent(0.0f, 1.0f);
    Test.Run(5.0f);
    TestTrue(TEXT("It leaves gladly"), Apart(*Horses[0], *Burning) > 45.0f);
    AActor* Hand = Test.AddBox(FVector(0.0, 1500.0, 90.0), FVector(20.0, 20.0, 90.0));
    ATNWKHorse* Led = Horses[2];
    Led->GetBehaviour()->Lead(Hand);
    Test.Run(20.0f);
    TestTrue(FString::Printf(TEXT("Led, it goes nearer (%.1f m)"), Apart(*Led, *Burning)), Apart(*Led, *Burning) < 22.0f && Apart(*Led, *Burning) > 11.5f);

    // Out, it is just a ruin. A cook fire keeps nobody off.
    Fire->Strength = 0.1f;
    Horses[4]->SetHeadingIntent(0.0f, 0.3f);
    Test.Run(14.0f);
    TestTrue(TEXT("A small fire is only stepped round"), Apart(*Horses[4], *Burning) < 14.0f);

    // Shots: a green horse runs from them, then settles by itself; a tied one stays.
    Fire->Strength = 0.0f;
    ATNWKHorse* Green = SpawnHorse(Test, FVector(40000.0, 0.0, 0.0), 0.0f, 0.05f);
    ATNWKHorse* Tied = SpawnHorse(Test, FVector(40000.0, 1500.0, 0.0), 0.0f, 0.05f);
    Tied->GetBehaviour()->Tie();
    Test.Run(0.5f);
    const FVector GreenStood = Green->GetActorLocation();
    const FVector TiedStood = Tied->GetActorLocation();
    UTNWKHorseSenseSubsystem* Senses = UTNWKHorseSenseSubsystem::Get(Green);
    if (!TestNotNull(TEXT("Senses"), Senses))
    {
        return false;
    }
    for (int32 Shot = 0; Shot < 3; ++Shot)
    {
        Senses->ReportSudden(ETNWKHorseStimulus::Gunfire, FVector(39000.0, 700.0, 100.0), 0.8f, 60.0f);
        Test.Run(2.2f);
    }
    TestTrue(TEXT("The green horse has moved off"), FVector::Dist2D(GreenStood, Green->GetActorLocation()) > 300.0);
    TestTrue(TEXT("Away from the shots"), Green->GetActorLocation().X > GreenStood.X);
    TestTrue(TEXT("The tied one is where it was"), FVector::Dist2D(TiedStood, Tied->GetActorLocation()) < 100.0);
    Test.Run(25.0f);
    TestTrue(TEXT("It settles"), Green->GetBehaviour()->GetMood() == ETNWKHorseMood::Settled && Green->GetVelocity().Size2D() < 5.0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKHorseThrowSafetyTest, "TNWK.Horses.ThrowSafety", TNWKHorseBehaviourTests::Flags)

bool FTNWKHorseThrowSafetyTest::RunTest(const FString& Parameters)
{
    // US-HOR-02 criterion 4: a thousand landings, none allowed that could kill.
    FRandomStream Seeded(1903);
    int32 Thrown = 0;
    for (int32 Trial = 0; Trial < 1000; ++Trial)
    {
        FTNWKThrowLanding Landing;
        Landing.DropMetres = Seeded.GetFraction() * 6.0f - 1.0f;
        Landing.WaterDepthMetres = Seeded.GetFraction() < 0.3f ? Seeded.GetFraction() * 3.0f : 0.0f;
        Landing.bBlocked = Seeded.GetFraction() < 0.1f;
        Landing.bInFire = Seeded.GetFraction() < 0.1f;
        Landing.SecondsToTrain = Seeded.GetFraction() < 0.2f ? Seeded.GetFraction() * 30.0f : 1000.0f;
        if (FTNWKThrowSafety::IsSafe(Landing))
        {
            ++Thrown;
            if (FMath::Abs(Landing.DropMetres) > 1.5f || Landing.WaterDepthMetres > 0.5f || Landing.bBlocked || Landing.bInFire || Landing.SecondsToTrain < 10.0f)
            {
                AddError(FString::Printf(TEXT("Trial %d allowed a landing that could kill."), Trial));
            }
        }
    }
    TestTrue(TEXT("Some landings are fine"), Thrown > 50 && Thrown < 900);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKHorseFormationTest, "TNWK.Horses.Formation", TNWKHorseBehaviourTests::Flags)

bool FTNWKHorseFormationTest::RunTest(const FString& Parameters)
{
    using namespace TNWKHorseBehaviourTests;

    // Talking range: out at 12 m, in at 10 m, never two changes within a second.
    FTNWKTalkRange Range;
    TestFalse(TEXT("11.9 m is still in"), Range.Update(11.9f, 1.0f));
    TestTrue(TEXT("12.1 m is out"), Range.Update(12.1f, 0.1f) && !Range.bInRange);
    TestFalse(TEXT("11 m is not back in"), Range.Update(11.0f, 1.0f));
    TestTrue(TEXT("9.9 m is"), Range.Update(9.9f, 0.5f) && Range.bInRange);
    TestFalse(TEXT("Not twice within a second"), Range.Update(13.0f, 0.5f));
    TestTrue(TEXT("Then it may"), Range.Update(13.0f, 0.6f));

    // US-HOR-02 criterion 5: walk, trot, canter, gallop and walk, with a bend, and Rosa alongside.
    FTNWKHorseTestWorld Test;
    ATNWKHorse* Nell = SpawnHorse(Test, FVector(-60000.0, 0.0, 0.0), 0.0f);
    ATNWKHorse* Rosa = SpawnHorse(Test, FVector(-60300.0, 400.0, 0.0), 0.0f);
    if (!TestNotNull(TEXT("Nell's horse"), Nell) || !TestNotNull(TEXT("Rosa's horse"), Rosa))
    {
        return false;
    }
    Test.Run(0.3f);
    Rosa->GetBehaviour()->RideWith(Nell);
    struct FLeg { float Pace; float Yaw; float Seconds; };
    const FLeg Legs[] = { { 0.2f, 0.0f, 12.0f }, { 0.5f, 0.0f, 12.0f }, { 0.7f, 40.0f, 14.0f }, { 1.0f, 40.0f, 14.0f }, { 0.2f, 0.0f, 14.0f } };
    int32 Ticks = 0;
    int32 Near = 0;
    float GapFor = 0.0f;
    float LongestGap = 0.0f;
    float Tightest = 100.0f;
    for (const FLeg& Leg : Legs)
    {
        Nell->SetHeadingIntent(Leg.Yaw, Leg.Pace);
        for (float Time = 0.0f; Time < Leg.Seconds; Time += FTNWKHorseTestWorld::Step)
        {
            Test.Tick();
            const float Between = Apart(*Nell, *Rosa);
            ++Ticks;
            Near += Between <= 12.0f ? 1 : 0;
            GapFor = Between > 12.0f ? GapFor + FTNWKHorseTestWorld::Step : 0.0f;
            LongestGap = FMath::Max(LongestGap, GapFor);
            Tightest = FMath::Min(Tightest, Between);
        }
    }
    TestTrue(FString::Printf(TEXT("Within 12 m for %.0f%% of the ride"), 100.0f * Near / Ticks), Near >= Ticks * 0.95f);
    TestTrue(FString::Printf(TEXT("Longest gap %.1f s"), LongestGap), LongestGap < 8.0f);
    TestTrue(FString::Printf(TEXT("Never on top of each other (%.1f m)"), Tightest), Tightest > 1.0f);
    TestTrue(TEXT("Alongside at the end"), Apart(*Nell, *Rosa) < 5.0f);

    // The leader stops; so does she, facing the same way.
    Nell->SetHeadingIntent(0.0f, 0.0f);
    Test.Run(8.0f);
    TestTrue(TEXT("Both stand"), Rosa->GetVelocity().Size2D() < 5.0 && Apart(*Nell, *Rosa) < 5.0f);
    TestTrue(TEXT("Facing the same way"), FMath::Abs(FTNWKHorseSteering::HeadingError(static_cast<float>(Nell->GetActorRotation().Yaw),
        static_cast<float>(Rosa->GetActorRotation().Yaw))) < 25.0f);
    return true;
}
#endif

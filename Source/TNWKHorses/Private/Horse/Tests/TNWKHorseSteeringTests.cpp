#include "Horse/TNWKHorse.h"
#include "Horse/TNWKHorseSteering.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Horse/Tests/TNWKHorseTestWorld.h"
#include "Misc/AutomationTest.h"

namespace TNWKHorseSteeringTests
{
    constexpr EAutomationTestFlags Flags =
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter;

    struct FTurnResult
    {
        float Seconds = 0.0f;
        float PeakRate = 0.0f;
        float Overshoot = 0.0f;
    };

    /** Turns through an angle at a constant speed and reports how it went. */
    FTurnResult Turn(float Degrees, float Speed, float Step)
    {
        const FTNWKHorseGaitTable Table = FTNWKHorseGaitTable::MakeDefault();
        const float Peak = FTNWKHorseSteering::PeakYawRate(Table, Speed);
        FTurnResult Result;
        float Yaw = 0.0f;
        float Rate = 0.0f;
        while (Result.Seconds < 10.0f && FMath::Abs(Degrees - Yaw) > 1.0f)
        {
            Rate = FTNWKHorseSteering::AdvanceTowardHeading(Rate, FTNWKHorseSteering::HeadingError(Yaw, Degrees), Peak, Table.TurnEaseSeconds, Step);
            Yaw += Rate * Step;
            Result.Seconds += Step;
            Result.PeakRate = FMath::Max(Result.PeakRate, FMath::Abs(Rate));
            Result.Overshoot = FMath::Max(Result.Overshoot, (Yaw - Degrees) * FMath::Sign(Degrees));
        }
        return Result;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKHorseSteeringLogicTest, "TNWK.Horses.SteeringLogic", TNWKHorseSteeringTests::Flags)

bool FTNWKHorseSteeringLogicTest::RunTest(const FString& Parameters)
{
    using namespace TNWKHorseSteeringTests;
    const FTNWKHorseGaitTable Table = FTNWKHorseGaitTable::MakeDefault();

    // Peak turn rates: quick at a stand and a walk, a real arc at a gallop, and no step between gaits.
    TestEqual(TEXT("Stand"), FTNWKHorseSteering::PeakYawRate(Table, 0.0f), 200.0f, 0.5f);
    TestEqual(TEXT("Walk"), FTNWKHorseSteering::PeakYawRate(Table, 1.7f), 160.0f, 0.5f);
    TestEqual(TEXT("Trot"), FTNWKHorseSteering::PeakYawRate(Table, 3.5f), 130.0f, 0.5f);
    TestEqual(TEXT("Canter"), FTNWKHorseSteering::PeakYawRate(Table, 6.0f), 105.0f, 0.5f);
    TestEqual(TEXT("Gallop"), FTNWKHorseSteering::PeakYawRate(Table, 13.0f), 80.0f, 0.5f);
    TestEqual(TEXT("Past a gallop"), FTNWKHorseSteering::PeakYawRate(Table, 20.0f), 80.0f, 0.5f);
    for (float Speed = 0.1f; Speed < 14.0f; Speed += 0.1f)
    {
        const float Change = FTNWKHorseSteering::PeakYawRate(Table, Speed - 0.1f) - FTNWKHorseSteering::PeakYawRate(Table, Speed);
        if (Change < -0.01f || Change > 4.0f)
        {
            AddError(FString::Printf(TEXT("Peak turn rate steps by %.1f at %.1f m/s."), Change, Speed));
        }
    }

    // The short way round, across the wrap.
    TestEqual(TEXT("170 to -170 is 20 right"), FTNWKHorseSteering::HeadingError(170.0f, -170.0f), 20.0f, 0.01f);
    TestEqual(TEXT("A wound-up camera yaw is read once round"), FTNWKHorseSteering::HeadingError(10.0f, 1085.0f), -5.0f, 0.01f);

    // Turns settle on the heading at any frame rate, never swinging past, never faster than the gait allows.
    for (const float Step : { 1.0f / 20.0f, 1.0f / 30.0f, 1.0f / 60.0f, 1.0f / 144.0f })
    {
        for (const float Speed : { 0.0f, 1.7f, 6.0f, 13.0f })
        {
            for (const float Degrees : { 5.0f, -45.0f, 90.0f, -179.0f })
            {
                const FTurnResult Result = Turn(Degrees, Speed, Step);
                const FString What = FString::Printf(TEXT("%.0f degrees at %.1f m/s, step %.3f"), Degrees, Speed, Step);
                TestTrue(What + TEXT(" does not overshoot"), Result.Overshoot < 0.1f);
                TestTrue(What + TEXT(" keeps to the peak rate"), Result.PeakRate <= FTNWKHorseSteering::PeakYawRate(Table, Speed) + 0.1f);
                TestTrue(What + TEXT(" arrives"), Result.Seconds < 0.75f + FMath::Abs(Degrees) / FTNWKHorseSteering::PeakYawRate(Table, Speed));
            }
        }
    }

    // Sharp turns slow the horse; small corrections do not.
    TestEqual(TEXT("A 20 degree correction costs nothing"), FTNWKHorseSteering::TurnSpeedCap(13.0f, 20.0f), 13.0f, 0.01f);
    TestTrue(TEXT("A right angle at a gallop is collected"), FTNWKHorseSteering::TurnSpeedCap(13.0f, 90.0f) < 9.0f);
    TestTrue(TEXT("Turning right round brings it nearly to a trot"), FTNWKHorseSteering::TurnSpeedCap(13.0f, -180.0f) < 3.6f);
    TestTrue(TEXT("At a walk it steps round almost on the spot"), FTNWKHorseSteering::TurnSpeedCap(1.7f, 180.0f) <= 0.71f);
    TestEqual(TEXT("No cap, no change of gait"), FTNWKHorseSteering::PaceCeilingForSpeed(Table, 13.0f), 1.0f);
    TestEqual(TEXT("Collected to a trot"), FTNWKHorseSteering::PaceCeilingForSpeed(Table, 3.25f), Table.Get(ETNWKHorseGait::Trot).PaceThreshold);

    // Hills, lean and the body.
    TestEqual(TEXT("Flat ground is full speed"), FTNWKHorseSteering::SlopeSpeedScale(0.0f), 1.0f);
    TestTrue(TEXT("Slower up a 20 degree hill"), FTNWKHorseSteering::SlopeSpeedScale(20.0f) < 0.8f);
    TestTrue(TEXT("Careful down a 20 degree hill"), FTNWKHorseSteering::SlopeSpeedScale(-20.0f) < 0.85f);
    TestTrue(TEXT("Leans right into a right turn"), FTNWKHorseSteering::LeanForTurn(6.0f, 60.0f) > 2.0f);
    TestTrue(TEXT("The lean is limited"), FTNWKHorseSteering::LeanForTurn(13.0f, -80.0f) >= -FTNWKHorseSteering::MaxLeanDegrees);
    const FTransform Rest = FTNWKHorseSteering::BodyPose(0.0f, 0.0f, 0.0f, 95.0f);
    TestTrue(TEXT("At rest the body frame is the capsule's centre"), Rest.Equals(FTransform::Identity, 0.001));
    const FTransform Leaning = FTNWKHorseSteering::BodyPose(10.0f, 0.0f, 0.0f, 95.0f);
    TestTrue(TEXT("It leans about the ground"), Leaning.TransformPosition(FVector(0.0, 0.0, -95.0)).Equals(FVector(0.0, 0.0, -95.0), 0.01));
    TestTrue(TEXT("A right lean carries the back right"), Leaning.TransformPosition(FVector(0.0, 0.0, 60.0)).Y > 10.0);
    const FTransform Climbing = FTNWKHorseSteering::BodyPose(0.0f, 15.0f, 0.0f, 95.0f);
    TestTrue(TEXT("Uphill lifts the chest"), Climbing.TransformPosition(FVector(60.0, 0.0, 0.0)).Z > 10.0);
    const FTransform Rearing = FTNWKHorseSteering::BodyPose(0.0f, 0.0f, 1.0f, 95.0f);
    TestTrue(TEXT("Rearing keeps the hind feet down"), Rearing.TransformPosition(FVector(-58.0, 0.0, -95.0)).Equals(FVector(-58.0, 0.0, -95.0), 0.01));
    TestTrue(TEXT("Rearing lifts the forehand"), Rearing.TransformPosition(FVector(60.0, 0.0, 0.0)).Z > 40.0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKHorseHeadingRideTest, "TNWK.Horses.HeadingRide", TNWKHorseSteeringTests::Flags)

bool FTNWKHorseHeadingRideTest::RunTest(const FString& Parameters)
{
    FTNWKHorseTestWorld Test;
    FActorSpawnParameters Always;
    Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    ATNWKHorse* Horse = Test.World->SpawnActor<ATNWKHorse>(FVector(0.0, 0.0, 98.0), FRotator::ZeroRotator, Always);
    if (!TestNotNull(TEXT("A horse"), Horse))
    {
        return false;
    }
    Test.Run(0.5f);
    const auto Yaw = [Horse]() { return static_cast<float>(Horse->GetActorRotation().Yaw); };
    const auto Speed = [Horse]() { return static_cast<float>(Horse->GetVelocity().Size2D()) / 100.0f; };

    // From a stand, asked to walk off to the right: it comes round at once, almost on the spot.
    const FVector From = Horse->GetActorLocation();
    Horse->SetHeadingIntent(90.0f, 0.3f);
    Test.Run(1.1f);
    TestTrue(FString::Printf(TEXT("Faces the new way within 1.1 s (yaw %.0f)"), Yaw()), FMath::Abs(FTNWKHorseSteering::HeadingError(Yaw(), 90.0f)) < 6.0f);
    TestTrue(TEXT("Without a wide loop"), FVector::Dist2D(From, Horse->GetActorLocation()) < 200.0);

    // Up to a gallop.
    Horse->SetHeadingIntent(90.0f, 1.0f);
    Test.Run(6.0f);
    TestTrue(TEXT("Gallops"), Horse->GetGait() == ETNWKHorseGait::Gallop);
    TestTrue(FString::Printf(TEXT("At speed (%.1f m/s)"), Speed()), Speed() > 12.5f);

    // Right round at a gallop: a real arc, no skating, collected on the way, and away again.
    Horse->SetHeadingIntent(-90.0f, 1.0f);
    float Seconds = 0.0f;
    float WorstSlip = 0.0f;
    float Slowest = 100.0f;
    float MostLean = 0.0f;
    while (Seconds < 5.0f && FMath::Abs(FTNWKHorseSteering::HeadingError(Yaw(), -90.0f)) > 3.0f)
    {
        Test.Tick();
        Seconds += FTNWKHorseTestWorld::Step;
        Slowest = FMath::Min(Slowest, Speed());
        MostLean = FMath::Max(MostLean, FMath::Abs(Horse->GetLocomotionFrame().LeanDegrees));
        if (Speed() > 1.0f)
        {
            WorstSlip = FMath::Max(WorstSlip, FMath::Abs(FTNWKHorseSteering::HeadingError(Yaw(), static_cast<float>(Horse->GetVelocity().Rotation().Yaw))));
        }
    }
    TestTrue(FString::Printf(TEXT("Comes about in under 3.5 s (%.1f)"), Seconds), Seconds < 3.5f);
    TestTrue(FString::Printf(TEXT("Never skates sideways (%.1f degrees)"), WorstSlip), WorstSlip < 8.0f);
    TestTrue(FString::Printf(TEXT("Slows itself for the turn (%.1f m/s)"), Slowest), Slowest < 8.0f && Slowest > 1.0f);
    TestTrue(TEXT("Leans into it"), MostLean > 3.0f);
    Test.Run(4.0f);
    TestTrue(FString::Printf(TEXT("Back at speed (%.1f m/s)"), Speed()), Speed() > 12.0f);

    // A released stick stops it straight, whatever heading comes with it.
    const float Before = Yaw();
    Horse->SetHeadingIntent(40.0f, 0.0f);
    Test.Run(4.0f);
    TestTrue(TEXT("Stops"), Horse->GetGait() == ETNWKHorseGait::Stand && Speed() < 0.05f);
    TestTrue(TEXT("Without swinging round"), FMath::Abs(FTNWKHorseSteering::HeadingError(Before, Yaw())) < 3.0f);

    // Turning to look, on the spot.
    const FVector Stood = Horse->GetActorLocation();
    Horse->FaceHeading(40.0f);
    Test.Run(1.8f);
    TestTrue(TEXT("Faces the way asked"), FMath::Abs(FTNWKHorseSteering::HeadingError(Yaw(), 40.0f)) < 2.0f);
    TestTrue(TEXT("Without moving off"), FVector::Dist2D(Stood, Horse->GetActorLocation()) < 10.0);

    // Reins still work, and a speed limit holds it inside its gait.
    const float Reined = Yaw();
    Horse->SetPaceIntent(0.5f);
    Horse->SetSteerIntent(1.0f);
    Horse->SetSpeedLimit(2.5f);
    Test.Run(0.8f);
    TestTrue(TEXT("Right rein turns right"), FTNWKHorseSteering::HeadingError(Reined, Yaw()) > 40.0f);
    Horse->SetSteerIntent(0.0f);
    Test.Run(2.0f);
    TestTrue(FString::Printf(TEXT("Held under its limit (%.2f m/s)"), Speed()), Speed() < 2.6f && Speed() > 2.2f);
    return true;
}
#endif

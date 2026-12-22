// The Names We Keep: unofficial fan concept. Original work.
//
// US-ANI-03 automation, as pure maths: TNWK.Anim.Limb, .FootSlide, .Response, .Terrain, .PosePop, .Load, .ApproachSlide,
// .HoldHands, .Alive and .LoadedTalk. No world, no assets, no rendering.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Locomotion/TNWKBody.h"
#include "Locomotion/TNWKMover.h"

#define TNWK_BODY_TEST_FLAGS (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

namespace TNWKBodyTest
{
    constexpr double Frame = 1.0 / 60.0;

    /** The ball of a foot in the world, read back from the finished pose, so the whole chain is measured. */
    FVector BallAt(const FTNWKBody& Person, const FTNWKBodyInput& In, int32 Side)
    {
        const FTNWKFigureProportions& Body = Person.GetProportions();
        const FTNWKFigurePose& Pose = Person.GetOutput().Pose;
        const FQuat Foot = Pose.Hip[Side] * Pose.Knee[Side] * Pose.Ankle[Side];
        const FVector Local = Pose.LegEnd(Body, Side) + Foot.RotateVector(FVector(Body.BallAhead, 0.0, -Body.AnkleHeight));
        return In.Location + FRotator(0.0, In.YawDegrees, 0.0).RotateVector(Local * Body.Scale);
    }

    /** FootSlideProbe: how far the ball of each foot wanders while it is planted. */
    struct FSlideProbe
    {
        FVector Planted[2] = { FVector::ZeroVector, FVector::ZeroVector };
        bool bWas[2] = { false, false };
        double Worst = 0.0;
        int32 Steps = 0;

        void Look(const FTNWKBody& Person, const FTNWKBodyInput& In)
        {
            for (int32 Side = 0; Side < 2; ++Side)
            {
                // Toes are still coming down in the first hundredths after the heel lands.
                const bool bNow = Person.IsPlanted(Side);
                const FVector Ball = BallAt(Person, In, Side);
                if (bNow && !bWas[Side])
                {
                    Planted[Side] = Ball;
                    ++Steps;
                }
                else if (bNow)
                {
                    Worst = FMath::Max(Worst, FVector::Dist2D(Ball, Planted[Side]));
                }
                bWas[Side] = bNow;
            }
        }
    };

    /** A person who is really driven by the mover. */
    struct FWalker
    {
        FTNWKBody Person;
        FTNWKMover Mover;
        FTNWKBodyInput In;
        FTNWKMoveInput Move;

        explicit FWalker(int32 Seed = 7, double Scale = 1.0)
            : Person(FTNWKFigureProportions::WithAnkles(Scale), Seed)
        {
            In.DeltaSeconds = Frame;
            Move.DeltaSeconds = Frame;
        }

        const FTNWKBodyOutput& Go(const FVector& Wanted)
        {
            Move.Location = In.Location;
            Move.YawDegrees = In.YawDegrees;
            Move.DesiredVelocity = Wanted;
            const FTNWKMoveOutput Moved = Mover.Tick(Move);
            In.Location = Moved.Location;
            In.YawDegrees = Moved.YawDegrees;
            In.WantedVelocity = Moved.WantedVelocity;
            return Person.Tick(In);
        }
    };

    /** A 20-degree slope from X = 300, then two steps of 16 cm. */
    class FHill : public ITNWKGroundProbe
    {
    public:
        static double HeightAt(double X)
        {
            const double Slope = FMath::Clamp(X - 300.0, 0.0, 400.0) * FMath::Tan(FMath::DegreesToRadians(20.0));
            return Slope + (X > 900.0 ? 16.0 : 0.0) + (X > 940.0 ? 16.0 : 0.0);
        }
        virtual bool FindGround(const FVector& At, FVector& OutPoint, FVector& OutNormal) const override
        {
            OutPoint = FVector(At.X, At.Y, HeightAt(At.X));
            OutNormal = At.X > 300.0 && At.X < 700.0 ? FVector(-FMath::Sin(FMath::DegreesToRadians(20.0)), 0.0, FMath::Cos(FMath::DegreesToRadians(20.0))) : FVector::UpVector;
            return true;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKAnimLimbTest, "TNWK.Anim.Limb", TNWK_BODY_TEST_FLAGS)

bool FTNWKAnimLimbTest::RunTest(const FString& Parameters)
{
    const FTNWKFigureProportions Body;
    FRandomStream Random(11);
    double Worst = 0.0;
    double WorstPole = 1.0;
    for (int32 Index = 0; Index < 400; ++Index)
    {
        FTNWKFigurePose Pose;
        const FVector Leg = FVector(Random.FRandRange(-50.0, 50.0), Random.FRandRange(-20.0, 20.0), Random.FRandRange(-68.0, -40.0));
        const TNWKLimb::FSolve LegSolve = TNWKLimb::SolveLeg(Leg, Body.Thigh, Body.Shank, FVector::ForwardVector);
        Pose.Hip[1] = LegSolve.Upper;
        Pose.Knee[1] = LegSolve.Lower;
        Worst = FMath::Max(Worst, FVector::Dist(Pose.LegEnd(Body, 1), Pose.HipLocation[1] + Leg));
        const FVector Halfway = Pose.HipLocation[1] + Leg * 0.5;
        WorstPole = FMath::Min(WorstPole, (Pose.KneeAt(Body, 1) - Halfway).X);

        const FVector Arm = FVector(Random.FRandRange(5.0, 38.0), Random.FRandRange(-20.0, 20.0), Random.FRandRange(-34.0, 20.0));
        const TNWKLimb::FSolve ArmSolve = TNWKLimb::SolveArm(Arm, Body.UpperArm, Body.Forearm, FVector(-0.5, 0.3, -0.8));
        Pose.Shoulder[0] = ArmSolve.Upper;
        Pose.Elbow[0] = ArmSolve.Lower;
        Worst = FMath::Max(Worst, FVector::Dist(Pose.Palm(Body, 0), Pose.ShoulderAt(Body, 0) + Arm));
    }
    TestTrue(TEXT("Limbs land on their targets"), Worst < 0.01);
    TestTrue(TEXT("Knees never bend backwards"), WorstPole > -0.01);
    const TNWKLimb::FSolve Far = TNWKLimb::SolveLeg(FVector(0.0, 0.0, -100.0), 43.0, 45.0, FVector::ForwardVector);
    TestEqual(TEXT("A target out of reach says by how much"), Far.ShortBy, 12.0, 0.01);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKAnimFootSlideTest, "TNWK.Anim.FootSlide", TNWK_BODY_TEST_FLAGS)

bool FTNWKAnimFootSlideTest::RunTest(const FString& Parameters)
{
    using namespace TNWKBodyTest;
    for (const double Speed : { 60.0, 140.0, 230.0, 320.0, 520.0 })
    {
        FWalker Walker(3, 1.03);
        FSlideProbe Probe;
        for (int32 Tick = 0; Tick < 900; ++Tick)
        {
            // Walk, curve, turn square, stop, and set off the other way.
            const double Time = Tick * Frame;
            const double Heading = Time < 4.0 ? 0.0 : Time < 7.0 ? (Time - 4.0) * 45.0 : Time < 9.0 ? 225.0 : 20.0;
            const bool bGo = Time > 0.5 && !(Time > 8.0 && Time < 10.0) && Time < 13.5;
            Walker.Go(bGo ? FRotator(0.0, Heading, 0.0).Vector() * Speed : FVector::ZeroVector);
            Probe.Look(Walker.Person, Walker.In);
        }
        AddInfo(FString::Printf(TEXT("%.0f cm/s: %d steps, worst slide %.2f cm"), Speed, Probe.Steps, Probe.Worst));
        TestTrue(FString::Printf(TEXT("No foot slides more than 2 cm at %.0f cm/s"), Speed), Probe.Worst < 2.0);
        TestTrue(FString::Printf(TEXT("Feet really step at %.0f cm/s"), Speed), Probe.Steps > 12);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKAnimResponseTest, "TNWK.Anim.Response", TNWK_BODY_TEST_FLAGS)

bool FTNWKAnimResponseTest::RunTest(const FString& Parameters)
{
    using namespace TNWKBodyTest;
    for (const double Heading : { 0.0, 90.0, 180.0 })
    {
        FWalker Walker;
        for (int32 Tick = 0; Tick < 120; ++Tick) { Walker.Go(FVector::ZeroVector); }
        const FTNWKFigurePose Rest = Walker.Person.GetOutput().Pose;
        const FVector From = Walker.In.Location;
        double Seen = 1.0;
        for (int32 Tick = 1; Tick <= 12 && Seen >= 1.0; ++Tick)
        {
            const FTNWKFigurePose& Now = Walker.Go(FRotator(0.0, Heading, 0.0).Vector() * 320.0).Pose;
            const FTNWKFigureProportions& Body = Walker.Person.GetProportions();
            const double Knee = FMath::Max(FVector::Dist(Now.KneeAt(Body, 0), Rest.KneeAt(Body, 0)), FVector::Dist(Now.KneeAt(Body, 1), Rest.KneeAt(Body, 1)));
            if (Knee > 4.0 && FVector::Dist2D(From, Walker.In.Location) > 2.0) { Seen = Tick * Frame; }
        }
        AddInfo(FString::Printf(TEXT("Heading %.0f: seen to move after %.3f s"), Heading, Seen));
        TestTrue(TEXT("The stick is answered within 100 ms"), Seen <= 0.1);
    }

    // Letting go stops the feet soon, and they end up under the body.
    FWalker Walker;
    for (int32 Tick = 0; Tick < 200; ++Tick) { Walker.Go(FVector(320.0, 0.0, 0.0)); }
    const FVector LetGo = Walker.In.Location;
    for (int32 Tick = 0; Tick < 75; ++Tick) { Walker.Go(FVector::ZeroVector); }
    TestTrue(TEXT("A jog stops within half a metre"), FVector::Dist2D(LetGo, Walker.In.Location) < 50.0);
    TestTrue(TEXT("Both feet are down"), Walker.Person.IsPlanted(0) && Walker.Person.IsPlanted(1));
    for (int32 Side = 0; Side < 2; ++Side)
    {
        TestTrue(TEXT("Feet are back under the body"), FVector::Dist2D(Walker.Person.GetFootWorld(Side), Walker.In.Location) < 18.0);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKAnimTerrainTest, "TNWK.Anim.Terrain", TNWK_BODY_TEST_FLAGS)

bool FTNWKAnimTerrainTest::RunTest(const FString& Parameters)
{
    using namespace TNWKBodyTest;
    const FHill Hill;
    for (const double Speed : { 140.0, 320.0 })
    {
        for (const double Way : { 1.0, -1.0 })
        {
            FWalker Walker;
            Walker.In.Ground = &Hill;
            Walker.In.Location = FVector(Way > 0.0 ? 0.0 : 1300.0, 0.0, FHill::HeightAt(Way > 0.0 ? 0.0 : 1300.0));
            Walker.In.YawDegrees = Way > 0.0 ? 0.0 : 180.0;
            int32 Frames = 0;
            int32 Bad = 0;
            while (FMath::Abs(Walker.In.Location.X - 650.0) < 660.0 && Frames < 4000)
            {
                Walker.Go(FVector(Way * Speed, 0.0, 0.0));
                Walker.In.Location.Z = FHill::HeightAt(Walker.In.Location.X);
                ++Frames;
                for (int32 Side = 0; Side < 2; ++Side)
                {
                    if (Walker.Person.IsPlanted(Side))
                    {
                        const FVector Ball = BallAt(Walker.Person, Walker.In, Side);
                        const FVector Foot = Walker.Person.GetFootWorld(Side);
                        FVector Under;
                        FVector Normal;
                        Hill.FindGround(Foot, Under, Normal);
                        // The plane the foot was put on, under the ball; for a moment after the heel lands, under the heel.
                        const double Plane = Under.Z - (Normal.X * (Ball.X - Under.X) + Normal.Y * (Ball.Y - Under.Y)) / Normal.Z;
                        const FTNWKFigureProportions& Body = Walker.Person.GetProportions();
                        const FTNWKFigurePose& Pose = Walker.Person.GetOutput().Pose;
                        const FQuat Sole = Pose.Hip[Side] * Pose.Knee[Side] * Pose.Ankle[Side];
                        const FVector Heel = Walker.In.Location + FRotator(0.0, Walker.In.YawDegrees, 0.0).RotateVector(
                            Pose.LegEnd(Body, Side) + Sole.RotateVector(FVector(0.0, 0.0, -Body.AnkleHeight)));
                        const double HeelPlane = Under.Z - (Normal.X * (Heel.X - Under.X) + Normal.Y * (Heel.Y - Under.Y)) / Normal.Z;
                        Bad += FMath::Min(FMath::Abs(Ball.Z - Plane), FMath::Abs(Heel.Z - HeelPlane)) > 2.0 ? 1 : 0;
                    }
                }
            }
            AddInfo(FString::Printf(TEXT("%.0f cm/s %s: %d of %d frames off the ground"), Speed, Way > 0.0 ? TEXT("up") : TEXT("down"), Bad, Frames));
            TestTrue(TEXT("Planted feet are within 2 cm of the ground in 99% of frames"), Bad <= Frames / 100);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKAnimPosePopTest, "TNWK.Anim.PosePop", TNWK_BODY_TEST_FLAGS)

bool FTNWKAnimPosePopTest::RunTest(const FString& Parameters)
{
    using namespace TNWKBodyTest;
    // Starts, stops and about-turns after a stretch of steady going. A pop is a joint that leaves the path it was on: the change
    // of its step, not the step. A sprint swings a knee harder than a walk, so what the steady gait does itself
    // is allowed for. The story allows 5 cm on top of that; this holds half of it.
    for (const double Speed : { 150.0, 320.0, 520.0 })
    {
        FWalker Walker(5);
        const FTNWKFigureProportions& Body = Walker.Person.GetProportions();
        FVector Last[9];
        FVector LastStep[9];
        double Worst = 0.0;
        double Steady = 0.0;
        for (int32 Tick = -300; Tick < 1500; ++Tick)
        {
            const int32 Part = Tick < 0 ? 0 : Tick / 75;
            const double Heading = (Part / 2) * 180.0 + (Part % 3) * 45.0;
            const FTNWKFigurePose& Pose = Walker.Go(Tick < 0 || Part % 2 == 1 ? FRotator(0.0, Heading, 0.0).Vector() * Speed : FVector::ZeroVector).Pose;
            const FVector Now[9] = { Pose.SpineLocation, Pose.NeckAt(Body), Pose.Palm(Body, 0), Pose.Palm(Body, 1), Pose.KneeAt(Body, 0), Pose.KneeAt(Body, 1),
                Pose.LegEnd(Body, 0), Pose.LegEnd(Body, 1), Pose.ElbowAt(Body, 0) };
            for (int32 Joint = 0; Joint < 9; ++Joint)
            {
                // Judged in the world's directions, so a turning body does not count.
                const FVector Here = FRotator(0.0, Walker.In.YawDegrees, 0.0).RotateVector(Now[Joint]);
                const FVector Moved = Here - Last[Joint];
                if (Tick > -150)
                {
                    double& Most = Tick < 0 ? Steady : Worst;
                    Most = FMath::Max(Most, FVector::Dist(Moved, LastStep[Joint]));
                }
                Last[Joint] = Here;
                LastStep[Joint] = Moved;
            }
        }
        AddInfo(FString::Printf(TEXT("%.0f cm/s: worst jump %.2f cm, steady going %.2f cm"), Speed, Worst, Steady));
        TestTrue(FString::Printf(TEXT("No joint jumps beyond the gait's own motion at %.0f cm/s"), Speed), Worst < Steady + 2.5);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKAnimLoadTest, "TNWK.Anim.Load", TNWK_BODY_TEST_FLAGS)

bool FTNWKAnimLoadTest::RunTest(const FString& Parameters)
{
    using namespace TNWKBodyTest;
    const auto Measure = [](double Kg, ETNWKSizeClass Size, double& OutStride, double& OutStance, double& OutSpeed)
    {
        FWalker Walker;
        Walker.In.LoadKg = Walker.Move.LoadKg = Kg;
        Walker.In.LoadSize = Walker.Move.LoadSize = Size;
        FVector LastDown[2];
        int32 Counted = 0;
        OutStride = OutStance = 0.0;
        for (int32 Tick = 0; Tick < 900; ++Tick)
        {
            const FTNWKBodyOutput& Out = Walker.Go(FVector(130.0, 0.0, 0.0));
            for (int32 Side = 0; Side < 2; ++Side)
            {
                if (!Out.bFootDown[Side]) { continue; }
                if (Tick > 300)
                {
                    OutStride += Out.FootAt[Side].X - LastDown[Side].X;
                    OutStance += FMath::Abs(Out.FootAt[0].Y - Out.FootAt[1].Y);
                    ++Counted;
                }
                LastDown[Side] = Out.FootAt[Side];
            }
        }
        OutStride /= FMath::Max(Counted, 1);
        OutStance /= FMath::Max(Counted, 1);
        OutSpeed = Walker.Person.GetOutput().Speed;
    };
    double Stride[4];
    double Stance[4];
    double Speed[4];
    Measure(0.0, ETNWKSizeClass::Small, Stride[0], Stance[0], Speed[0]);
    Measure(0.4, ETNWKSizeClass::Small, Stride[1], Stance[1], Speed[1]);
    Measure(22.5, ETNWKSizeClass::Long, Stride[2], Stance[2], Speed[2]);
    Measure(70.0, ETNWKSizeClass::Person, Stride[3], Stance[3], Speed[3]);
    AddInfo(FString::Printf(TEXT("Stride empty %.0f, table %.0f, person %.0f; stance %.1f, %.1f, %.1f"), Stride[0], Stride[2], Stride[3], Stance[0], Stance[2], Stance[3]));
    TestEqual(TEXT("Envelopes do not change the walk"), Stride[1], Stride[0], 1.0);
    TestTrue(TEXT("The table shortens the stride by 15%"), Stride[2] <= Stride[0] * 0.85);
    TestTrue(TEXT("The table widens the stance by 10%"), Stance[2] >= Stance[0] * 1.1);
    TestTrue(TEXT("A person carried forces a walk"), FTNWKLoadFeel::For(70.0, ETNWKSizeClass::Person).MaxSpeed <= 130.0 && Speed[3] < 130.0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKAnimApproachSlideTest, "TNWK.Anim.ApproachSlide", TNWK_BODY_TEST_FLAGS)

bool FTNWKAnimApproachSlideTest::RunTest(const FString& Parameters)
{
    using namespace TNWKBodyTest;
    FRandomStream Random(2026);
    double Worst = 0.0;
    double Longest = 0.0;
    int32 Arrived = 0;
    double WorstTurn = 0.0;
    for (int32 Run = 0; Run < 200; ++Run)
    {
        FTNWKApproachMark Mark;
        Mark.bValid = true;
        Mark.YawDegrees = Random.FRandRange(-180.0, 180.0);
        FWalker Walker(Run);
        // Mostly 2 to 8 m, and some from where a player really presses the button.
        const double Away = Run % 4 == 0 ? Random.FRandRange(5.0, 150.0) : Random.FRandRange(200.0, 800.0);
        Walker.In.Location = FRotator(0.0, Random.FRandRange(-180.0, 180.0), 0.0).Vector() * Away;
        Walker.In.YawDegrees = Random.FRandRange(-180.0, 180.0);
        FTNWKApproach Approach;
        Approach.Begin(Mark);
        FSlideProbe Probe;
        for (int32 Tick = 0; Tick < 900; ++Tick)
        {
            const double Yaw = Walker.In.YawDegrees;
            const FTNWKMoveOutput Moved = Approach.Tick(Walker.In.Location, Yaw, Frame);
            Walker.In.Location = Moved.Location;
            Walker.In.YawDegrees = Moved.YawDegrees;
            Walker.In.WantedVelocity = Moved.WantedVelocity;
            Walker.Person.Tick(Walker.In);
            Probe.Look(Walker.Person, Walker.In);
            WorstTurn = FMath::Max(WorstTurn, FMath::Abs(FMath::FindDeltaAngleDegrees(Yaw, Moved.YawDegrees)));
            if (!Approach.IsActive())
            {
                Arrived += Moved.bArrived ? 1 : 0;
                if (Away < 150.0) { Longest = FMath::Max(Longest, Tick * Frame); }
                break;
            }
        }
        Worst = FMath::Max(Worst, Probe.Worst);
        TestTrue(TEXT("Stands on the mark"), FVector::Dist2D(Walker.In.Location, Mark.Location) < 0.5);
        TestTrue(TEXT("Faces the right way"), FMath::Abs(FMath::FindDeltaAngleDegrees(Walker.In.YawDegrees, Mark.YawDegrees)) < 1.0);
    }
    AddInfo(FString::Printf(TEXT("%d of 200 arrived; worst slide %.2f cm; last 1.5 m took up to %.2f s; fastest turn %.1f degrees a frame"), Arrived, Worst, Longest, WorstTurn));
    TestEqual(TEXT("Every approach arrives"), Arrived, 200);
    TestTrue(TEXT("No step slides more than 2 cm"), Worst < 2.0);
    TestTrue(TEXT("The last steps never keep the player waiting"), Longest < 1.8);
    TestTrue(TEXT("Nobody snaps round"), WorstTurn < 8.0);

    // Held still by a wall, the approach gives up instead of trapping the player.
    FTNWKApproachMark Mark;
    Mark.bValid = true;
    Mark.Location = FVector(200.0, 0.0, 0.0);
    FTNWKApproach Approach;
    Approach.Begin(Mark);
    bool bBlocked = false;
    for (int32 Tick = 0; Tick < 120 && !bBlocked; ++Tick) { bBlocked = Approach.Tick(FVector::ZeroVector, 0.0, Frame).bBlocked; }
    TestTrue(TEXT("A blocked approach says so"), bBlocked);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKAnimHoldHandsTest, "TNWK.Anim.HoldHands", TNWK_BODY_TEST_FLAGS)

bool FTNWKAnimHoldHandsTest::RunTest(const FString& Parameters)
{
    using namespace TNWKBodyTest;
    // HandHandleProbe: a crate held in front over the yard, walking, turning and stopping.
    FWalker Walker;
    Walker.In.LoadKg = Walker.Move.LoadKg = 20.0;
    Walker.In.LoadSize = Walker.Move.LoadSize = ETNWKSizeClass::TwoHanded;
    int32 Frames = 0;
    int32 Bad = 0;
    double Worst = 0.0;
    for (int32 Tick = 0; Tick < 3000; ++Tick)
    {
        const int32 Part = Tick / 150;
        const FRotator Facing(0.0, Walker.In.YawDegrees, 0.0);
        for (int32 Side = 0; Side < 2; ++Side)
        {
            Walker.In.bHold[Side] = true;
        }
        const FVector Wanted = Part % 3 == 0 ? FVector::ZeroVector : FRotator(0.0, Part * 70.0, 0.0).Vector() * 160.0;
        // The crate moves with the body; its handles are read after the body has moved, as in the game.
        Walker.Move.Location = Walker.In.Location;
        Walker.Move.YawDegrees = Walker.In.YawDegrees;
        Walker.Move.DesiredVelocity = Wanted;
        const FTNWKMoveOutput Moved = Walker.Mover.Tick(Walker.Move);
        Walker.In.Location = Moved.Location;
        Walker.In.YawDegrees = Moved.YawDegrees;
        Walker.In.WantedVelocity = Moved.WantedVelocity;
        for (int32 Side = 0; Side < 2; ++Side)
        {
            Walker.In.HoldAt[Side] = Moved.Location + FRotator(0.0, Moved.YawDegrees, 0.0).RotateVector(FVector(36.0, Side == 0 ? -24.0 : 24.0, 98.0));
        }
        const FTNWKBodyOutput& Out = Walker.Person.Tick(Walker.In);
        if (Tick > 15)
        {
            const double Error = FMath::Max(Out.HandError[0], Out.HandError[1]);
            ++Frames;
            Bad += Error > 1.0 ? 1 : 0;
            Worst = FMath::Max(Worst, Error);
        }
    }
    AddInfo(FString::Printf(TEXT("%d of %d frames over 1 cm, worst %.2f cm"), Bad, Frames, Worst));
    TestTrue(TEXT("Hands are within 1 cm in 99% of frames"), Bad * 100 <= Frames);
    TestTrue(TEXT("Hands are never 3 cm out"), Worst < 3.0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKAnimAliveTest, "TNWK.Anim.Alive", TNWK_BODY_TEST_FLAGS)

bool FTNWKAnimAliveTest::RunTest(const FString& Parameters)
{
    using namespace TNWKBodyTest;
    const FTNWKFigureProportions Body = FTNWKFigureProportions::WithAnkles();
    const auto Travel = [&Body](const TFunctionRef<void(int32, FTNWKBodyInput&)>& Change, int32 Seed, double (&OutMoved)[4])
    {
        FTNWKBody Person(Body, Seed);
        FTNWKBodyInput In;
        In.DeltaSeconds = Frame;
        FVector Last[4];
        for (double& Moved : OutMoved) { Moved = 0.0; }
        for (int32 Tick = 0; Tick < 1200; ++Tick)
        {
            Change(Tick, In);
            const FTNWKFigurePose& Pose = Person.Tick(In).Pose;
            const FVector Now[4] = { Pose.NeckAt(Body) + (Pose.Spine * Pose.Neck).RotateVector(FVector(12.0, 0.0, 16.0)), Pose.Palm(Body, 0), Pose.Palm(Body, 1), Pose.LegEnd(Body, 0) };
            for (int32 Index = 0; Index < 4; ++Index)
            {
                if (Tick > 60) { OutMoved[Index] += FVector::Dist(Now[Index], Last[Index]); }
                Last[Index] = Now[Index];
            }
        }
    };
    double Still[4];
    Travel([](int32, FTNWKBodyInput&) {}, 1, Still);
    TestTrue(TEXT("A person standing still looks about"), Still[0] > 20.0);
    TestTrue(TEXT("and breathes"), Still[1] > 5.0);
    TestTrue(TEXT("but their feet stay put"), Still[3] < 0.5);

    double Talking[4];
    Travel([](int32, FTNWKBodyInput& In) { In.bSpeaking = true; }, 1, Talking);
    TestTrue(TEXT("Talking moves the hands"), Talking[1] + Talking[2] > 400.0);

    double Holding[4];
    Travel([](int32, FTNWKBodyInput& In)
    {
        In.bSpeaking = true;
        In.bHold[0] = true;
        In.HoldAt[0] = FVector(34.0, -20.0, 104.0);
    }, 1, Holding);
    TestTrue(TEXT("A hand that holds something keeps hold through a gesture"), Holding[1] < 1.0);
    TestTrue(TEXT("while the other still talks"), Holding[2] > 150.0);

    // Eyes follow, but no neck turns past its limit.
    FTNWKBody Person(Body, 4);
    FTNWKBodyInput In;
    In.DeltaSeconds = Frame;
    In.bLook = true;
    In.LookAt = FVector(200.0, 200.0, 160.0);
    for (int32 Tick = 0; Tick < 90; ++Tick) { Person.Tick(In); }
    const FTNWKFigurePose& Pose = Person.GetOutput().Pose;
    const double Eyes = (Pose.Spine * Pose.Neck).Rotator().Yaw;
    TestEqual(TEXT("Looks at what they are told to"), Eyes, 45.0, 7.0);
    TestTrue(TEXT("The neck stays inside its range"), FMath::Abs(Pose.Neck.Rotator().Yaw) <= 76.5);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

// The Names We Keep: unofficial fan concept. Original work.
//
// US-ANI-05 automation, as pure maths: TNWK.Carry.Yard100, .Doorway100, .Interrupt and .NoFailBot. No world, no assets.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Carry/TNWKPairedCarry.h"
#include "Locomotion/TNWKBody.h"

#define TNWK_CARRY_TEST_FLAGS (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

namespace TNWKCarryTest
{
    constexpr double Frame = 1.0 / 60.0;

    /** The yard: gentle humps of a few centimetres. */
    class FYard : public ITNWKGroundProbe
    {
    public:
        virtual bool FindGround(const FVector& At, FVector& OutPoint, FVector& OutNormal) const override
        {
            OutPoint = FVector(At.X, At.Y, 5.0 * FMath::Sin(At.X / 170.0) + 4.0 * FMath::Sin(At.Y / 130.0 + 1.0));
            OutNormal = FVector(-5.0 / 170.0 * FMath::Cos(At.X / 170.0), -4.0 / 130.0 * FMath::Cos(At.Y / 130.0 + 1.0), 1.0).GetSafeNormal();
            return true;
        }
    };

    FTNWKBodyInput BodyFor(const FTNWKCarryOutput& Out, int32 Who, const ITNWKGroundProbe* Ground)
    {
        FTNWKBodyInput In;
        In.DeltaSeconds = Frame;
        In.Location = Out.Carrier[Who].Location;
        In.YawDegrees = Out.Carrier[Who].YawDegrees;
        In.WantedVelocity = Out.Carrier[Who].WantedVelocity;
        In.Ground = Ground;
        In.LoadKg = 22.5;
        In.LoadSize = ETNWKSizeClass::Long;
        for (int32 Side = 0; Side < 2; ++Side)
        {
            In.bHold[Side] = Out.bHolding;
            In.HoldAt[Side] = Out.Carrier[Who].HandAt[Side];
        }
        return In;
    }

    FTNWKOpening ReadingRoomDoor(bool bDoorOn)
    {
        FTNWKOpening Door;
        Door.OpeningId = TEXT("doorway_reading_room");
        Door.bDoorOn = bDoorOn;
        return Door;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKCarryYardTest, "TNWK.Carry.Yard100", TNWK_CARRY_TEST_FLAGS)

bool FTNWKCarryYardTest::RunTest(const FString& Parameters)
{
    using namespace TNWKCarryTest;
    const FYard Yard;
    FRandomStream Random(1891);
    int32 Samples = 0;
    int32 Bad = 0;
    double Worst = 0.0;
    double WorstLag = 0.0;
    double Slowest = 0.0;
    for (int32 Run = 0; Run < 100; ++Run)
    {
        FTNWKPairedCarry Carry;
        const double StartYaw = Random.FRandRange(-60.0, 60.0);
        Carry.Begin(FTNWKCarryShape(), FVector::ZeroVector, StartYaw);
        FTNWKBody People[2] = { FTNWKBody(FTNWKFigureProportions(), Run), FTNWKBody(FTNWKFigureProportions(), Run + 500) };
        double Stick = 0.0;
        double StickWant = 0.0;
        double Seconds = 0.0;
        double Travelled = 0.0;
        while (Travelled < 2500.0 && Seconds < 60.0)
        {
            // A hand on a stick: it wanders, and now and then lets go for a moment.
            const int32 Tick = FMath::RoundToInt32(Seconds / Frame);
            if (Tick % 45 == 0) { StickWant = Random.FRandRange(-45.0, 45.0); }
            Stick += (StickWant - Stick) * 0.08;
            FTNWKCarryInput In;
            In.DeltaSeconds = Frame;
            In.Ground = &Yard;
            In.WantedVelocity = Tick % 400 > 380 ? FVector::ZeroVector : FRotator(0.0, Stick, 0.0).Vector() * 320.0;
            const FTNWKCarryOutput& Out = Carry.Tick(In);
            Seconds += Frame;
            Travelled = Out.Carrier[0].Location.X;
            for (int32 Who = 0; Who < 2; ++Who)
            {
                const FTNWKBodyOutput& Body = People[Who].Tick(BodyFor(Out, Who, &Yard));
                if (Seconds > 0.5)
                {
                    const double Error = FMath::Max(Body.HandError[0], Body.HandError[1]);
                    ++Samples;
                    Bad += Error > 1.0 ? 1 : 0;
                    Worst = FMath::Max(Worst, Error);
                }
            }
            if (Seconds > 0.5) { WorstLag = FMath::Max(WorstLag, Out.PartnerLag); }
        }
        Slowest = FMath::Max(Slowest, Seconds);
    }
    AddInfo(FString::Printf(TEXT("%d of %d hand samples over 1 cm, worst %.2f cm; worst partner lag %.0f ms; slowest crossing %.1f s"), Bad, Samples, Worst, WorstLag * 1000.0, Slowest));
    TestTrue(TEXT("Hands are within 1 cm of their handles in 99% of frames"), Bad * 100 <= Samples);
    TestTrue(TEXT("The partner is never more than 150 ms behind"), WorstLag <= 0.15);
    TestTrue(TEXT("Every run crosses the yard"), Slowest < 60.0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKCarryDoorwayTest, "TNWK.Carry.Doorway100", TNWK_CARRY_TEST_FLAGS)

bool FTNWKCarryDoorwayTest::RunTest(const FString& Parameters)
{
    using namespace TNWKCarryTest;
    const FTNWKCarryShape Table;
    TestTrue(TEXT("The table does not fit with the door on, turned or not"), TNWKFit::Judge(Table, ReadingRoomDoor(true)) == ETNWKFitOutcome::DoesNotFit);
    TestTrue(TEXT("It fits with the door off"), TNWKFit::Judge(Table, ReadingRoomDoor(false)) == ETNWKFitOutcome::Fits);
    FTNWKCarryShape Board;
    Board.HalfSize = FVector(95.0, 50.0, 4.0);
    TestTrue(TEXT("A wide board fits when it is turned"), TNWKFit::Judge(Board, ReadingRoomDoor(true)) == ETNWKFitOutcome::FitsWhenTurned);

    FRandomStream Random(34);
    double WorstReaction = 0.0;
    int32 Through = 0;
    for (int32 Run = 0; Run < 200; ++Run)
    {
        const bool bDoorOn = Run < 100;
        const FTNWKOpening Door = ReadingRoomDoor(bDoorOn);
        FTNWKPairedCarry Carry;
        // Door on: any angle a player might try. Door off: roughly lined up, as someone would who wants to get through.
        const double Yaw = bDoorOn ? Random.FRandRange(-40.0, 40.0) : Random.FRandRange(-14.0, 14.0);
        const FVector Start(-420.0, bDoorOn ? Random.FRandRange(-60.0, 60.0) : Random.FRandRange(-20.0, 20.0), 0.0);
        Carry.Begin(Table, Start, Yaw);
        double MetAt = -1.0;
        double ReactedAt = -1.0;
        FVector LastMiddle = Start;
        for (int32 Tick = 0; Tick < 900; ++Tick)
        {
            FTNWKCarryInput In;
            In.DeltaSeconds = Frame;
            In.Openings = TConstArrayView<FTNWKOpening>(&Door, 1);
            const FTNWKCarryOutput& Before = Carry.GetOutput();
            // Steer the middle of the load at the doorway, then square on through it.
            const FVector Aim = FVector(FMath::Max(LastMiddle.X + 160.0, bDoorOn ? 0.0 : -200.0), 0.0, 0.0) - Before.Carrier[0].Location;
            In.WantedVelocity = Tick < 60 ? FVector::ZeroVector : Aim.GetSafeNormal2D() * 320.0;
            In.bTurn = bDoorOn && Tick > 450;
            const FTNWKCarryOutput& Out = Carry.Tick(In);
            const FVector Middle = Out.Carrier[0].Location + FRotator(0.0, Out.Carrier[0].YawDegrees, 0.0).Vector() * Table.CarrierReach;
            TestTrue(TEXT("The load is never inside the frame"), !TNWKFit::Touches(Table, Middle, Out.Carrier[0].YawDegrees, Out.TiltDegrees, Door));
            const bool bHeld = Tick > 100 && FVector::Dist2D(Middle, LastMiddle) < 0.25;
            if (bHeld && MetAt < 0.0) { MetAt = Tick * Frame; }
            if (Out.bBlockedNow && ReactedAt < 0.0) { ReactedAt = Tick * Frame; }
            LastMiddle = Middle;
        }
        if (bDoorOn)
        {
            TestTrue(TEXT("With the door on it stays outside"), LastMiddle.X < 0.0);
            TestTrue(TEXT("They react when it meets the frame"), ReactedAt > 0.0);
            if (MetAt > 0.0 && ReactedAt > 0.0) { WorstReaction = FMath::Max(WorstReaction, ReactedAt - MetAt); }
        }
        else
        {
            Through += LastMiddle.X > 150.0 ? 1 : 0;
        }
    }
    AddInfo(FString::Printf(TEXT("Worst reaction %.2f s after stopping; %d of 100 went through with the door off"), WorstReaction, Through));
    TestTrue(TEXT("Both react within 0.3 s"), WorstReaction <= 0.3);
    TestEqual(TEXT("With the door off, everyone gets the table in"), Through, 100);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKCarryInterruptTest, "TNWK.Carry.Interrupt", TNWK_CARRY_TEST_FLAGS)

bool FTNWKCarryInterruptTest::RunTest(const FString& Parameters)
{
    using namespace TNWKCarryTest;
    for (const int32 At : { 20, 90, 300 })
    {
        FTNWKPairedCarry Carry;
        Carry.Begin(FTNWKCarryShape(), FVector::ZeroVector, 10.0);
        FTNWKCarryInput In;
        In.DeltaSeconds = Frame;
        In.WantedVelocity = FVector(320.0, 60.0, 0.0);
        for (int32 Tick = 0; Tick < At; ++Tick) { Carry.Tick(In); }
        Carry.SetDown();
        double Impact = 100.0;
        double WorstDrop = 0.0;
        double LastZ = Carry.GetOutput().Load.GetLocation().Z;
        int32 Took = 0;
        while (Carry.IsActive() && Took < 300)
        {
            const FTNWKCarryOutput& Out = Carry.Tick(In);
            Impact = Out.SinkSpeed;
            WorstDrop = FMath::Max(WorstDrop, LastZ - Out.Load.GetLocation().Z);
            LastZ = Out.Load.GetLocation().Z;
            ++Took;
        }
        TestTrue(TEXT("It is put down within a second"), Took < 60);
        TestTrue(TEXT("It meets the ground at under 0.3 m/s"), Impact < 30.0);
        TestTrue(TEXT("It is lowered, not dropped"), WorstDrop < 2.0);
        TestEqual(TEXT("It stands on the ground"), LastZ, 0.0, 0.05);

        const FVector Left = Carry.GetOutput().Load.GetLocation();
        const double Yaw = Carry.GetOutput().Load.Rotator().Yaw;
        for (int32 Tick = 0; Tick < 120; ++Tick) { Carry.Tick(In); }
        TestTrue(TEXT("Down stays down"), FVector::Dist(Carry.GetOutput().Load.GetLocation(), Left) < 0.01);
        Carry.Begin(FTNWKCarryShape(), Left, Yaw);
        In.WantedVelocity = FVector::ZeroVector;
        const FVector Again = Carry.Tick(In).Load.GetLocation();
        TestTrue(TEXT("It resumes where it was left"), FVector::Dist2D(Again, Left) < 1.0);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKCarryNoFailBotTest, "TNWK.Carry.NoFailBot", TNWK_CARRY_TEST_FLAGS)

bool FTNWKCarryNoFailBotTest::RunTest(const FString& Parameters)
{
    using namespace TNWKCarryTest;
    // Pushes at random, lets go at random, turns the load for no reason and waits: the load is always held, and always gets there.
    FRandomStream Random(5);
    for (int32 Run = 0; Run < 60; ++Run)
    {
        FTNWKPairedCarry Carry;
        Carry.Begin(FTNWKCarryShape(), FVector::ZeroVector, 0.0);
        FTNWKCarryInput In;
        In.DeltaSeconds = Run % 3 == 0 ? 1.0 / 30.0 : Frame;
        for (int32 Tick = 0; Tick < 1500; ++Tick)
        {
            if (Tick % 20 == 0)
            {
                In.WantedVelocity = Random.FRand() < 0.35f ? FVector::ZeroVector : FRotator(0.0, Random.FRandRange(-180.0, 180.0), 0.0).Vector() * 520.0;
                In.bTurn = Random.FRand() < 0.2f;
            }
            const FTNWKCarryOutput& Out = Carry.Tick(In);
            TestTrue(TEXT("Never dropped"), Out.bHolding && !Out.Load.GetLocation().ContainsNaN());
        }
        In.bTurn = false;
        In.WantedVelocity = FVector::ZeroVector;
        const double Begin = Carry.GetOutput().Carrier[0].Location.X;
        for (int32 Tick = 0; Tick < 600; ++Tick)
        {
            In.WantedVelocity = FVector(300.0, 0.0, 0.0);
            Carry.Tick(In);
        }
        TestTrue(TEXT("It still goes where it is taken"), Carry.GetOutput().Carrier[0].Location.X > Begin + 300.0);
    }
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

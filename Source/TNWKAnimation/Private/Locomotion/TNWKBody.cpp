// The Names We Keep: unofficial fan concept. Original work.

#include "Locomotion/TNWKBody.h"

#include "Locomotion/TNWKMover.h"

namespace TNWKBodyRules
{
    /** A person jogs from about 2.2 m/s. */
    constexpr double WalkMost = 190.0;
    constexpr double RunLeast = 260.0;
    constexpr double ToesOut = 5.0;
    constexpr double Placed = 150.0;
    /** Share of the leg's full length the hips allow a planted foot to use. */
    constexpr double Reach = 0.985;
    constexpr double HeelMost = 62.0;

    double SideSign(int32 Side) { return Side == 0 ? -1.0 : 1.0; }
    double Follow(double Rate, double Step) { return 1.0 - FMath::Exp(-Rate * Step); }
    /** Wraps a cycle difference into -0.5 to 0.5. */
    double HalfTurn(double Value) { return Value - FMath::FloorToDouble(Value + 0.5); }
}

FTNWKBody::FTNWKBody(const FTNWKFigureProportions& InBody, int32 Seed)
    : Body(InBody)
    , Random(Seed)
{
    using namespace TNWKBodyRules;
    BreathPhase = Random.FRandRange(0.0, UE_DOUBLE_TWO_PI); // Nobody breathes in step.
    ShiftIn = Random.FRandRange(1.0, 6.0);
    GlanceIn = Random.FRandRange(0.5, 4.0);
    NodIn = Random.FRandRange(1.0, 4.0);
    ShiftTarget = Random.FRand() < 0.5f ? -0.6 : 0.6;
}

FVector FTNWKBody::ToFigure(const FTNWKBodyInput& In, const FVector& World) const
{
    using namespace TNWKBodyRules;
    return FRotator(0.0, In.YawDegrees, 0.0).UnrotateVector(World - In.Location) / Body.Scale;
}

FVector FTNWKBody::NeutralFoot(const FTNWKBodyInput& In, int32 Side, double HalfWidth) const
{
    using namespace TNWKBodyRules;
    return In.Location + FRotator(0.0, In.YawDegrees, 0.0).RotateVector(FVector(0.0, SideSign(Side) * HalfWidth * Body.Scale, 0.0));
}

double FTNWKBody::Cycle(const FFoot& Foot, const FGait& Gait) const
{
    using namespace TNWKBodyRules;
    return Foot.bSwing ? Gait.Stance + Foot.Part * (1.0 - Gait.Stance) : Foot.Part * Gait.Stance;
}

void FTNWKBody::ProbeFoot(const FTNWKBodyInput& In, FFoot& Foot) const
{
    using namespace TNWKBodyRules;
    Foot.ProbedAt = Foot.Target;
    Foot.ProbedZ = In.Location.Z;
    Foot.Normal = FVector::UpVector;
    FVector Point;
    FVector Normal;
    if (In.Ground && In.Ground->FindGround(FVector(Foot.Target.X, Foot.Target.Y, In.Location.Z), Point, Normal))
    {
        Foot.ProbedZ = Point.Z;
        Foot.Normal = Normal;
    }
}

void FTNWKBody::RaiseFoot(FFoot& Foot) const
{
    using namespace TNWKBodyRules;
    Foot.bSwing = true;
    Foot.Part = 0.0;
    Foot.Rate = 0.0;
    Foot.FromNormal = Foot.Normal;
    Foot.From = Foot.End - Foot.Normal * (Body.AnkleHeight * Body.Scale);
    Foot.Ground = Foot.From;
    Foot.FromYaw = Foot.Yaw;
    Foot.FromHeel = Foot.Heel;
    Foot.ProbedAt = FVector(UE_BIG_NUMBER);
}

void FTNWKBody::Start(const FTNWKBodyInput& In)
{
    using namespace TNWKBodyRules;
    const FTNWKLoadFeel Feel = FTNWKLoadFeel::For(In.LoadKg, In.LoadSize);
    for (int32 Side = 0; Side < 2; ++Side)
    {
        FFoot& Foot = Feet[Side];
        Foot = FFoot();
        Foot.Target = NeutralFoot(In, Side, Body.HipHalfWidth * 1.1 * Feel.StanceScale);
        ProbeFoot(In, Foot);
        Foot.Ground = FVector(Foot.Target.X, Foot.Target.Y, Foot.ProbedZ);
        Foot.Yaw = In.YawDegrees + SideSign(Side) * ToesOut;
        Foot.End = Foot.Ground + Foot.Normal * (Body.AnkleHeight * Body.Scale);
    }
    LastLocation = In.Location;
    LastYaw = In.YawDegrees;
    FloorZ = In.Location.Z;
    Velocity = Acceleration = FVector::ZeroVector;
    Behind = TurnRate = Moving = StalledSeconds = 0.0;
    HipDrop.Reset(1.6);
    HipSide.Reset(0.0);
    HipAhead.Reset(0.0);
    LeanForward.Reset(0.0);
    LeanRight.Reset(0.0);
    ArmSwing.Reset(0.0);
    ArmsMoving.Reset(0.0);
    ArmsRunning.Reset(0.0);
    Impact.Reset(0.0);
    bWalking = false;
    bStarted = true;
}

FTNWKBody::FGait FTNWKBody::MakeGait(const FTNWKBodyInput& In, double Speed) const
{
    using namespace TNWKBodyRules;
    const FTNWKLoadFeel Feel = FTNWKLoadFeel::For(In.LoadKg, In.LoadSize);
    FGait Gait;
    const double Pace = Speed / Body.Scale;
    Gait.Run = FMath::SmoothStep(WalkMost, RunLeast, Pace);

    // Longer strides first, then quicker ones. Going sideways, or under a load, the steps shorten and quicken instead.
    double Stride = (62.0 + 0.46 * Pace) * Feel.StrideScale;
    if (Speed > 1.0)
    {
        const double Ahead = FMath::Abs(FRotator(0.0, In.YawDegrees, 0.0).UnrotateVector(Velocity).X) / Speed;
        Stride *= FMath::Lerp(0.62, 1.0, FMath::Clamp(Ahead, 0.0, 1.0));
    }
    // A slow walk is short steps, not slow motion.
    Gait.CyclesPerSecond = FMath::Max(Pace / Stride, 0.68);
    Stride = Pace / Gait.CyclesPerSecond;
    const double Loaded = 1.0 - Feel.StrideScale;
    Gait.Stance = FMath::Lerp(FMath::Lerp(0.66, 0.60, FMath::Clamp(Pace / 150.0, 0.0, 1.0)) + 0.12 * Loaded,
        FMath::GetMappedRangeValueClamped(FVector2D(RunLeast, 520.0), FVector2D(0.40, 0.27), Pace), Gait.Run);
    Gait.Travel = Stride * Gait.Stance * Body.Scale;
    Gait.Front = FMath::Lerp(0.37, 0.36, Gait.Run);
    Gait.HalfWidth = Body.HipHalfWidth * FMath::Lerp(1.1, FMath::Lerp(0.8, 0.45, Gait.Run), FMath::Clamp(Pace / 80.0, 0.0, 1.0)) * Feel.StanceScale;
    Gait.Lift = FMath::Lerp(FMath::Lerp(5.0, 8.0, FMath::Clamp(Pace / 120.0, 0.0, 1.0)),
        FMath::GetMappedRangeValueClamped(FVector2D(RunLeast, 520.0), FVector2D(17.0, 30.0), Pace), Gait.Run) * Body.Scale;
    return Gait;
}

const FTNWKBodyOutput& FTNWKBody::Tick(const FTNWKBodyInput& In)
{
    using namespace TNWKBodyRules;
    for (int32 Side = 0; Side < 2; ++Side)
    {
        Out.bFootDown[Side] = false;
        Out.HandError[Side] = 0.0;
    }
    if (In.DeltaSeconds <= 0.0)
    {
        return Out;
    }
    if (!bStarted || FVector::DistSquared(In.Location, LastLocation) > Placed * Placed)
    {
        const bool bFirst = !bStarted;
        Start(In);
        PoseBlend = 1.0;
        LastPose = In.Pose;
        if (bFirst)
        {
            HeadYaw.Reset(0.0);
            HeadPitch.Reset(0.0);
        }
    }
    if (In.Pose != LastPose)
    {
        PoseFrom = Out.Pose;
        PoseBlend = 0.0;
        LastPose = In.Pose;
        if (In.Pose == ETNWKBodyPose::OnFoot)
        {
            Start(In);
        }
    }

    // Speed is measured from where the person really went, so a wall or a slope is believed at once.
    const double Step = FMath::Min(In.DeltaSeconds, 1.0 / 15.0);
    FVector Went = (In.Location - LastLocation) / In.DeltaSeconds;
    Went.Z = 0.0;
    const FVector Before = Velocity;
    Velocity += (Went - Velocity) * Follow(38.0, Step);
    Acceleration += ((Velocity - Before) / Step - Acceleration) * Follow(20.0, Step);
    TurnRate += (FMath::FindDeltaAngleDegrees(LastYaw, In.YawDegrees) / In.DeltaSeconds - TurnRate) * Follow(16.0, Step);
    LastLocation = In.Location;
    LastYaw = In.YawDegrees;
    FloorZ = FMath::Clamp(FloorZ + (In.Location.Z - FloorZ) * Follow(14.0, Step), In.Location.Z - 25.0, In.Location.Z + 25.0);
    Behind = In.Pose == ETNWKBodyPose::OnFoot ? (In.Location.Z - FloorZ) / Body.Scale : 0.0;
    Out.Speed = Velocity.Size();

    const bool bOnFoot = In.Pose == ETNWKBodyPose::OnFoot;
    const FGait Gait = MakeGait(In, bOnFoot ? Out.Speed : 0.0);
    if (bOnFoot)
    {
        TickFeet(In, Gait, Step);
    }
    else
    {
        bWalking = false;
    }
    Moving += ((bWalking ? FMath::Clamp(Out.Speed / 90.0, 0.0, 1.0) : 0.0) - Moving) * Follow(14.0, Step);
    TickMind(In, Step);
    SettleHips(In, Gait, Step);

    FTNWKFigurePose Pose;
    PoseTrunk(In, Gait, Step, Pose);
    PoseArms(In, Gait, Step, Pose);
    PoseHead(In, Step, Pose);
    PoseLegs(In, Pose);

    PoseBlend = FMath::Min(1.0, PoseBlend + Step / 0.3);
    Out.Pose = PoseBlend < 1.0 ? FTNWKFigurePose::Blend(PoseFrom, Pose, FMath::SmoothStep(0.0, 1.0, PoseBlend)) : Pose;
    for (int32 Side = 0; Side < 2; ++Side)
    {
        if (In.bHold[Side])
        {
            Out.HandError[Side] = FVector::Dist(Out.Pose.Palm(Body, Side), ToFigure(In, In.HoldAt[Side])) * Body.Scale;
        }
    }
    return Out;
}

// ---------------------------------------------------------------------------------------------------------------
// Feet

void FTNWKBody::TickFeet(const FTNWKBodyInput& In, const FGait& Gait, double Step)
{
    using namespace TNWKBodyRules;
    const double Speed = Out.Speed;
    const bool bAsking = In.WantedVelocity.SizeSquared2D() > 400.0;
    StalledSeconds = bAsking && Speed < 8.0 ? StalledSeconds + Step : 0.0;
    const bool bWants = bAsking && StalledSeconds < 0.2;
    const bool bWasWalking = bWalking;
    bWalking = bWants || Speed > (bWasWalking ? 9.0 : 14.0);
    StillSeconds = bWalking ? 0.0 : StillSeconds + Step;

    FVector Along = Speed > 9.0 ? Velocity / Speed : In.WantedVelocity.GetSafeNormal2D();
    if (bWalking && !bWasWalking && !Feet[0].bSwing && !Feet[1].bSwing)
    {
        // Step off with the foot that trails, or the one on the side we are going to, in the very frame the body is asked to move.
        const FVector Right = FRotator(0.0, In.YawDegrees, 0.0).RotateVector(FVector::RightVector);
        double Trail[2];
        for (int32 Side = 0; Side < 2; ++Side)
        {
            const FVector FromHome = Feet[Side].Ground - NeutralFoot(In, Side, Gait.HalfWidth);
            Trail[Side] = -(FromHome | Along) + SideSign(Side) * (Right | Along) * 14.0;
        }
        const int32 First = Trail[1] >= Trail[0] ? 1 : 0;
        RaiseFoot(Feet[First]);
        Feet[1 - First].Part = 0.48; // It is already under the hip, half way through its stance.
    }

    for (int32 Side = 0; Side < 2; ++Side)
    {
        FFoot& Foot = Feet[Side];
        FFoot& Other = Feet[1 - Side];
        // Two feet keep half a cycle apart: whichever is late hurries.
        const double Late = HalfTurn(Cycle(Other, Gait) - Cycle(Foot, Gait) - 0.5);
        const double Hurry = bWalking ? FMath::Clamp(1.0 + 1.3 * Late, 0.65, 1.6) : 1.0;

        const FVector Home = NeutralFoot(In, Side, Gait.HalfWidth);
        if (!Foot.bSwing)
        {
            if (Foot.Heel < 0.0)
            {
                Foot.Heel = FMath::Min(0.0, Foot.Heel + 130.0 * Step); // Toes come down after the heel.
            }
            if (bWalking)
            {
                Foot.Part += Gait.CyclesPerSecond / Gait.Stance * Hurry * Step;
                const double Trailing = -((Foot.Ground - Home) | Along);
                if ((Foot.Part >= 1.0 || Trailing > Gait.Travel * (1.0 - Gait.Front) + 5.0) && (!Other.bSwing || Gait.Run > 0.4))
                {
                    RaiseFoot(Foot);
                }
            }
            continue;
        }

        const double Away = FVector::Dist2D(Foot.Ground, Home) / Body.Scale;
        const double WantRate = bWalking ? Gait.CyclesPerSecond / (1.0 - Gait.Stance) * Hurry
            : 1.0 / FMath::GetMappedRangeValueClamped(FVector2D(10.0, 45.0), FVector2D(0.32, 0.2), Away);
        // Hurrying eases in, so the place the foot is heading for never jumps.
        Foot.Rate = Foot.Rate > 0.0 ? Foot.Rate + (WantRate - Foot.Rate) * Follow(14.0, Step) : WantRate;
        const double Reached = Foot.Part + Foot.Rate * Step;
        const double Remain = (1.0 - Reached) / Foot.Rate; // Below zero when it landed part way through this frame.
        Foot.Part = FMath::Min(1.0, Reached);

        // Land where the hip will be, a little ahead of it, turned as far as the body will have turned.
        const double Turning = FMath::Clamp(TurnRate * Remain, -40.0, 40.0);
        Foot.Target = In.Location + FRotator(0.0, Turning, 0.0).RotateVector(Home - In.Location) + Velocity * Remain;
        if (bWalking)
        {
            Foot.Target += FRotator(0.0, Turning * 0.5, 0.0).RotateVector(Along) * (Gait.Travel * Gait.Front);
        }
        if (FVector::DistSquared2D(Foot.Target, Foot.ProbedAt) > FMath::Square(Reached >= 1.0 ? 1.5 : 9.0))
        {
            ProbeFoot(In, Foot);
        }
        // Between probes the ground carries on at the slope that was found.
        const FVector Past = Foot.Target - Foot.ProbedAt;
        const double TargetZ = Foot.ProbedZ - (Foot.Normal.X * Past.X + Foot.Normal.Y * Past.Y) / FMath::Max(Foot.Normal.Z, 0.5);

        double WantYaw = In.YawDegrees + Turning + SideSign(Side) * ToesOut;
        if (bWalking && Speed > 20.0)
        {
            const double Aside = FMath::FindDeltaAngleDegrees(In.YawDegrees, Along.Rotation().Yaw);
            WantYaw += FMath::Abs(Aside) < 75.0 ? Aside * 0.3 : 0.0;
        }
        const double Through = FMath::SmoothStep(0.0, 1.0, Foot.Part);
        Foot.Yaw = Foot.FromYaw + FMath::FindDeltaAngleDegrees(Foot.FromYaw, WantYaw) * Through;
        Foot.Heel = FMath::Lerp(Foot.FromHeel, bWalking ? -14.0 * Moving * (1.0 - Gait.Run) : 0.0, Through);

        // Up early onto a step, down late off one, and clear of the ground in between.
        const double Rise = TargetZ - Foot.From.Z;
        const double Climb = Rise > 0.0 ? FMath::SmoothStep(0.0, 0.55, Foot.Part) : FMath::SmoothStep(0.35, 1.0, Foot.Part);
        const double Clear = Gait.Lift * FMath::Square(FMath::Sin(UE_DOUBLE_PI * FMath::Pow(Foot.Part, 0.82)));
        Foot.Ground = FVector(FMath::Lerp(Foot.From.X, Foot.Target.X, Through), FMath::Lerp(Foot.From.Y, Foot.Target.Y, Through),
            Foot.From.Z + Rise * Climb + Clear);
        if (Foot.Part >= 1.0)
        {
            Foot.bSwing = false;
            Foot.Part = 0.0;
            Foot.Ground = FVector(Foot.Target.X, Foot.Target.Y, TargetZ);
            const double Weight = FMath::Clamp(0.25 + Speed / 520.0 * 0.65 + In.LoadKg / 45.0 * 0.25, 0.0, 1.0);
            Out.bFootDown[Side] = true;
            Out.FootAt[Side] = Foot.Ground;
            Out.FootWeight[Side] = static_cast<float>(Weight);
            Impact.Rate += (bWalking ? 34.0 : 14.0) * Weight; // The knees take it.
        }
    }

    if (!bWalking && !Feet[0].bSwing && !Feet[1].bSwing)
    {
        // Standing: a foot left behind by a stop, a turn or a shove steps back under the body, the worse one first.
        double Worst = 0.0;
        int32 Which = INDEX_NONE;
        for (int32 Side = 0; Side < 2; ++Side)
        {
            const double Off = FVector::Dist2D(Feet[Side].Ground, NeutralFoot(In, Side, Gait.HalfWidth)) / Body.Scale;
            const double Twisted = FMath::Abs(FMath::FindDeltaAngleDegrees(Feet[Side].Yaw, In.YawDegrees + SideSign(Side) * ToesOut));
            const double Bad = Off / 12.0 + Twisted / 36.0;
            if (Bad > Worst)
            {
                Worst = Bad;
                Which = Side;
            }
        }
        if (Which != INDEX_NONE && (Worst > 1.0 || (StillSeconds > 0.12 && Worst > 0.45)))
        {
            RaiseFoot(Feet[Which]);
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Hips

FVector FTNWKBody::HipAt(int32 Side) const
{
    using namespace TNWKBodyRules;
    // The hip on the side of the leading leg swings forward with it.
    const double Swung = -SideSign(Side) * 1.8 * ArmSwing.Value * Moving;
    return FVector(HipAhead.Value + Swung, SideSign(Side) * Body.HipHalfWidth + HipSide.Value, Body.HipHeight - HipDrop.Value - Behind);
}

FVector FTNWKBody::SlopeUnder(const FFoot& Foot)
{
    return Foot.bSwing ? FMath::Lerp(Foot.FromNormal, Foot.Normal, FMath::SmoothStep(0.0, 1.0, Foot.Part)).GetSafeNormal() : Foot.Normal;
}

FVector FTNWKBody::RaisedEnd(const FTNWKBodyInput& In, const FFoot& Foot, double HeelDegrees) const
{
    const FVector Up = FRotator(0.0, In.YawDegrees, 0.0).UnrotateVector(SlopeUnder(Foot));
    const FVector Flat = ToFigure(In, Foot.Ground) + Up * Body.AnkleHeight;
    if (HeelDegrees <= 0.0)
    {
        return Flat;
    }
    const FVector Ahead = FQuat::FindBetweenNormals(FVector::UpVector, Up).RotateVector(FRotator(0.0, Foot.Yaw - In.YawDegrees, 0.0).Vector());
    double Sin;
    double Cos;
    FMath::SinCos(&Sin, &Cos, FMath::DegreesToRadians(HeelDegrees));
    return Flat + Ahead * (Sin * Body.AnkleHeight + (1.0 - Cos) * Body.BallAhead) + Up * (Sin * Body.BallAhead - (1.0 - Cos) * Body.AnkleHeight);
}

void FTNWKBody::SettleHips(const FTNWKBodyInput& In, const FGait& Gait, double Step)
{
    using namespace TNWKBodyRules;
    if (In.Pose != ETNWKBodyPose::OnFoot)
    {
        HipDrop.Update(0.0, 12.0, 1.0, Step);
        HipSide.Update(0.0, 12.0, 1.0, Step);
        HipAhead.Update(0.0, 12.0, 1.0, Step);
        return;
    }
    const FTNWKLoadFeel Feel = FTNWKLoadFeel::For(In.LoadKg, In.LoadSize);

    // The weight goes over whichever foot is carrying it.
    double Over = 0.0;
    double Leading[2];
    for (int32 Side = 0; Side < 2; ++Side)
    {
        const FFoot& Foot = Feet[Side];
        if (bWalking && !Foot.bSwing)
        {
            Over += SideSign(Side) * FMath::Sin(UE_DOUBLE_PI * FMath::Clamp(Foot.Part, 0.0, 1.0));
        }
        else if (!bWalking && Feet[1 - Side].bSwing)
        {
            Over += SideSign(Side);
        }
        Leading[Side] = ToFigure(In, Foot.Ground).X / 42.0;
    }
    ArmSwing.Update(FMath::Clamp((Leading[0] - Leading[1]) * 0.5, -1.15, 1.15), 26.0, 0.8, Step);
    const double Idle = 1.0 - Moving;
    HipSide.Update(Over * FMath::Lerp(2.6, 1.2, Gait.Run) * Feel.StanceScale + WeightShift.Value * 3.2 * Idle + In.Balance.HipOffset.Y, 11.0, 0.9, Step);
    HipAhead.Update(LeanForward.Value * 0.22 + In.Balance.HipOffset.X - Feel.LeanBack * 0.35, 13.0, 0.9, Step);

    double Base = 1.6 + Moving * FMath::Lerp(2.8, 6.5, Gait.Run) + Feel.Crouch + In.Balance.Crouch + Impact.Update(0.0, 17.0, 0.7, Step)
        + FMath::Abs(WeightShift.Value) * 0.5 * Idle;
    if (Gait.Run > 0.0)
    {
        // Running: lowest in the middle of each stance, highest in the air.
        Base += Gait.Run * 3.0 * FMath::Cos(2.0 * UE_DOUBLE_TWO_PI * (Cycle(Feet[0], Gait) - Gait.Stance * 0.5));
    }
    for (int32 Side = 0; Side < 2; ++Side)
    {
        // Something held low is met with the knees, not only the back.
        const double Low = 62.0 - ToFigure(In, In.HoldAt[Side]).Z;
        if (In.bHold[Side] && Low > 0.0)
        {
            Base += FMath::Min(Low, 60.0) * 0.55 * FMath::SmoothStep(0.0, 1.0, Hold[Side]) * (In.bHold[1 - Side] ? 0.5 : 1.0);
        }
    }

    // How far the hips must sink for each foot to reach the ground. This is also what makes a walk rise and fall.
    const double Longest = Body.LegLength() * Reach;
    double Needed[2] = { -100.0, -100.0 };
    const auto DropFor = [this, &In, Longest](const FFoot& Foot, int32 Side, double Heel)
    {
        const FVector End = RaisedEnd(In, Foot, Heel);
        const FVector Hip = HipAt(Side);
        const double Flat = FMath::Square(End.X - Hip.X) + FMath::Square(End.Y - Hip.Y);
        return Body.HipHeight - Behind - (End.Z + FMath::Sqrt(FMath::Max(0.0, Longest * Longest - Flat)));
    };
    const double EasyHeel = FMath::Lerp(4.0, FMath::Lerp(34.0, 50.0, Gait.Run), Moving);
    double Wanted = Base;
    for (int32 Side = 0; Side < 2; ++Side)
    {
        const FFoot& Foot = Feet[Side];
        const bool bBehind = Leading[Side] < 0.0;
        if (!Foot.bSwing)
        {
            Needed[Side] = DropFor(Foot, Side, bBehind ? EasyHeel : 0.0);
            if (bBehind && bWalking)
            {
                Needed[Side] = FMath::Min(Needed[Side], Base + FMath::Lerp(8.0, 2.0, Gait.Run)); // A trailing foot lets go before it drags the body down.
            }
        }
        else if (Foot.Part > 0.45)
        {
            // Sink to meet the ground before the foot gets there.
            Needed[Side] = DropFor(Foot, Side, 0.0) - 7.0 * (1.0 - FMath::SmoothStep(0.45, 0.95, Foot.Part));
        }
        Wanted = FMath::Max(Wanted, Needed[Side]);
    }
    HipDrop.Update(FMath::Min(Wanted, Base + 22.0), 28.0, 1.0, Step);

    for (int32 Side = 0; Side < 2; ++Side)
    {
        FFoot& Foot = Feet[Side];
        if (Foot.bSwing)
        {
            Foot.End = Foot.Ground + SlopeUnder(Foot) * (Body.AnkleHeight * Body.Scale);
            continue;
        }
        // A planted foot gives by lifting its heel, no faster than a heel lifts; then the hips give a little. If even that is
        // not enough the foot has been left behind, and it steps.
        const FVector Hip = HipAt(Side);
        const auto TooFar = [this, &In, &Foot, &Hip, Longest](double Raised)
        {
            return FVector::DistSquared(RaisedEnd(In, Foot, Raised), Hip) > Longest * Longest;
        };
        const double MostNow = Leading[Side] < 0.0 ? FMath::Min(HeelMost, FMath::Max(Foot.Heel, 0.0) + FMath::Lerp(520.0, 800.0, Gait.Run) * Step) : 0.0;
        double Heel = bWalking && Leading[Side] < 0.0 ? FMath::Min(MostNow, FMath::Lerp(24.0, 48.0, Gait.Run) * Moving * FMath::SmoothStep(FMath::Lerp(0.55, 0.4, Gait.Run), 1.0, Foot.Part)) : 0.0;
        if (TooFar(Heel))
        {
            if (TooFar(MostNow))
            {
                Heel = MostNow;
                const double More = DropFor(Foot, Side, Heel) - HipDrop.Value;
                if (More > FMath::Lerp(2.5, 1.0, Gait.Run) && !(Gait.Run < 0.4 && Feet[1 - Side].bSwing && Feet[1 - Side].Part < 0.7 && More < 7.0))
                {
                    RaiseFoot(Foot);
                    continue;
                }
                HipDrop.Value += FMath::Max(More, 0.0);
            }
            else
            {
                double Least = Heel;
                double Most = MostNow;
                for (int32 Try = 0; Try < 9; ++Try)
                {
                    const double Middle = (Least + Most) * 0.5;
                    (TooFar(Middle) ? Least : Most) = Middle;
                }
                Heel = Most;
            }
        }
        if (Heel > 0.0 || Foot.Heel > 0.0)
        {
            Foot.Heel = Heel;
        }
        const FVector Raised = RaisedEnd(In, Foot, Heel) * Body.Scale;
        Foot.End = In.Location + FRotator(0.0, In.YawDegrees, 0.0).RotateVector(Raised);
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Life

void FTNWKBody::TickMind(const FTNWKBodyInput& In, double Step)
{
    using namespace TNWKBodyRules;
    // Breath comes back slowly after a run or a heavy lift.
    const double Working = FMath::Clamp((bWalking ? (Out.Speed - 240.0) / 280.0 : 0.0) + In.LoadKg / 60.0, 0.0, 1.0);
    Effort += (Working - Effort) * Follow(Working > Effort ? 0.25 : 0.09, Step);
    BreathPhase = FMath::Fmod(BreathPhase + FMath::Lerp(1.45, 3.6, Effort) * Step, UE_DOUBLE_TWO_PI * 100.0);

    ShiftIn -= Step;
    if (ShiftIn <= 0.0)
    {
        ShiftTarget = (ShiftTarget > 0.0 ? -1.0 : 1.0) * Random.FRandRange(0.45, 1.0);
        ShiftIn = Random.FRandRange(4.5, 11.0);
    }
    WeightShift.Update(bWalking ? 0.0 : ShiftTarget, 2.6, 1.0, Step);

    GlanceIn -= Step;
    if (GlanceIn <= 0.0)
    {
        bGlancing = !bGlancing;
        GlanceYaw = bGlancing ? Random.FRandRange(-38.0, 38.0) : 0.0;
        GlancePitch = bGlancing ? Random.FRandRange(-9.0, 6.0) : 0.0;
        GlanceIn = bGlancing ? Random.FRandRange(0.8, 2.2) : Random.FRandRange(2.2, 6.5);
    }

    Talk += ((In.bSpeaking ? 1.0 : 0.0) - Talk) * Follow(9.0, Step);
    TalkPhase = FMath::Fmod(TalkPhase + Step, 1000.0);
    NodAge += Step;
    if (GestureLength > 0.0)
    {
        GestureAge += Step;
        if (GestureAge >= GestureLength)
        {
            GestureLength = 0.0;
            GestureIn = Random.FRandRange(0.1, 0.9);
        }
    }
    else if (In.bSpeaking)
    {
        GestureIn -= Step;
        if (GestureIn <= 0.0)
        {
            const float Pick = Random.FRand();
            GestureHands = Pick < 0.45f ? 2 : Pick < 0.7f ? 1 : Pick < 0.9f ? 3 : 0; // Bit 0 the left hand, bit 1 the right.
            GestureLift = Random.FRandRange(0.5, 1.1);
            GestureOpen = Random.FRandRange(0.0, 1.0);
            GestureLength = Random.FRandRange(0.9, 1.9);
            GestureAge = 0.0;
            if (GestureHands == 0 || Random.FRand() < 0.5f)
            {
                NodAge = -0.18;
            }
        }
    }
    else
    {
        GestureIn = 0.05; // The next line opens with the hands awake.
        if (In.bListening)
        {
            NodIn -= Step;
            if (NodIn <= 0.0)
            {
                NodAge = 0.0;
                NodIn = Random.FRandRange(2.4, 6.0);
            }
        }
    }
}

void FTNWKBody::PoseTrunk(const FTNWKBodyInput& In, const FGait& Gait, double Step, FTNWKFigurePose& Pose)
{
    using namespace TNWKBodyRules;
    const FTNWKLoadFeel Feel = FTNWKLoadFeel::For(In.LoadKg, In.LoadSize);
    const FRotator Facing(0.0, In.YawDegrees, 0.0);
    const bool bOnFoot = In.Pose == ETNWKBodyPose::OnFoot;
    const FVector Push = Facing.UnrotateVector(Acceleration) / 981.0;
    // Leaning into what is asked for starts before the speed does, so the stick is answered at once.
    const FVector Ask = bOnFoot && StalledSeconds < 0.2 && !In.WantedVelocity.IsNearlyZero()
        ? Facing.UnrotateVector(In.WantedVelocity - Velocity) / 200.0 : FVector::ZeroVector;
    const FVector Going = Facing.UnrotateVector(Velocity);

    double Forward = FMath::Clamp(Push.X * 9.5, -8.0, 9.0) + FMath::Clamp(Ask.X * 3.5, -3.0, 5.0);
    double Right = FMath::Clamp(Push.Y * 11.0, -9.0, 9.0) + FMath::Clamp(Ask.Y * 2.5, -3.0, 3.0);
    if (bOnFoot)
    {
        Forward += FMath::Clamp(Going.X / 520.0, -0.5, 1.2) * FMath::Lerp(5.0, 9.0, Gait.Run) - Feel.LeanBack;
    }
    else
    {
        // A seat pushes back: riders and passengers sway against the start and into the turn.
        Forward = -Forward * 0.6;
        Right *= 0.5;
    }
    LeanForward.Update(Forward, 15.0, 0.72, Step);
    LeanRight.Update(Right, 13.0, 0.75, Step);

    const double Breath = FMath::Sin(BreathPhase) * FMath::Lerp(0.7, 2.2, Effort);
    const double TalkIn = Talk * (In.Pose == ETNWKBodyPose::Sit ? 5.0 : 2.0);
    const double LookTwist = FMath::Clamp(HeadYaw.Value * 0.24, -18.0, 18.0) * (1.0 - 0.7 * Moving);
    const double Counter = -FMath::Lerp(5.0, 10.0, Gait.Run) * ArmSwing.Value * Moving;
    const double Shifted = -1.7 * WeightShift.Value * (bOnFoot ? 1.0 - Moving : 0.3) - 0.35 * (HipSide.Value - WeightShift.Value * 3.2 * (1.0 - Moving));
    const FRotator Trunk(-LeanForward.Value - TalkIn + Breath + In.Balance.LeanPitch, LookTwist + Counter + In.Balance.Twist,
        LeanRight.Value + Shifted + In.Balance.LeanRoll);
    Pose.Spine = Trunk.Quaternion();
    Pose.SpineLocation = FVector(HipAhead.Value, HipSide.Value, Body.SpineHeight - HipDrop.Value - Behind + 0.25 * FMath::Sin(BreathPhase));
}

void FTNWKBody::PoseArms(const FTNWKBodyInput& In, const FGait& Gait, double Step, FTNWKFigurePose& Pose)
{
    using namespace TNWKBodyRules;
    FVector Target[2];
    double Grip[2];
    for (int32 Side = 0; Side < 2; ++Side)
    {
        Hold[Side] = FMath::Clamp(Hold[Side] + (In.bHold[Side] ? Step : -Step) / 0.16, 0.0, 1.0);
        Grip[Side] = In.bHold[Side] ? FMath::SmoothStep(0.0, 1.0, Hold[Side]) : 0.0;
        Target[Side] = ToFigure(In, In.HoldAt[Side]);
    }

    // The back helps a hand that cannot quite reach.
    const double ArmReach = Body.ArmLength() * 0.985;
    double Helped = 0.0;
    for (int32 Try = 0; Try < 6; ++Try)
    {
        double Short = 0.0;
        for (int32 Side = 0; Side < 2; ++Side)
        {
            if (Grip[Side] > 0.0 && Target[Side].X > 0.0)
            {
                Short = FMath::Max(Short, (FVector::Dist(Pose.ShoulderAt(Body, Side), Target[Side]) - ArmReach) * Grip[Side]);
            }
        }
        if (Short <= 0.05 || Helped > 42.0)
        {
            break;
        }
        const double More = FMath::RadiansToDegrees(Short / Body.ShoulderAbove) * 1.25;
        Helped += More;
        Pose.Spine = FRotator(-More, 0.0, 0.0).Quaternion() * Pose.Spine;
    }

    const FRotator Trunk = Pose.Spine.Rotator();
    const double Stirred = ArmsMoving.Update(Moving, 10.0, 1.0, Step);
    const double Running = ArmsRunning.Update(Gait.Run * Moving, 9.0, 1.0, Step);
    const double Breath = FMath::Sin(BreathPhase);
    const double Through = GestureLength > 0.0 ? GestureAge / GestureLength : 1.0;
    const double Gesture = FMath::SmoothStep(0.0, 0.26, Through) * (1.0 - FMath::SmoothStep(0.62, 1.0, Through));
    const FVector Push = FRotator(0.0, In.YawDegrees, 0.0).UnrotateVector(Acceleration) / 981.0;
    // The free hand shields the face; the left if both are free.
    const int32 ShieldSide = In.bHold[0] && !In.bHold[1] ? 1 : 0;
    for (int32 Side = 0; Side < 2; ++Side)
    {
        const double Outward = -SideSign(Side);
        const double Ahead = SideSign(Side) * ArmSwing.Value; // The right arm goes with the left leg.
        double Pitch;
        double Bend;
        double Roll = Outward * 5.0;
        switch (In.Pose)
        {
        case ETNWKBodyPose::Sit:
            Pitch = 30.0 + 0.8 * Breath;
            Bend = 58.0;
            Roll = -Outward * 5.0;
            break;
        case ETNWKBodyPose::Ride:
            Pitch = 22.0 - FMath::Clamp(Push.X * 6.0, -8.0, 8.0);
            Bend = 58.0;
            break;
        default:
            // Hanging arms stay upright under a leaning back, trail a start, and swing against the legs.
            Pitch = Ahead * FMath::Lerp(19.0, 36.0, Running) * Stirred - Trunk.Pitch * 0.75 - FMath::Clamp(Push.X * 5.0, -7.0, 7.0) - 5.0 * Running
                + 1.2 * Breath * (1.0 - Stirred);
            Bend = FMath::Lerp(11.0, FMath::Lerp(16.0, 78.0, Running) + FMath::Max(-0.4, Ahead) * FMath::Lerp(12.0, 18.0, Running), Stirred);
            Roll = Outward * (5.0 + 1.0 * Effort * Breath + 3.0 * Running) - Trunk.Roll * 0.5;
            break;
        }
        if (GestureHands & (1 << Side))
        {
            const double Beat = Gesture * Talk * GestureLift;
            Pitch += (In.Pose == ETNWKBodyPose::OnFoot ? 24.0 : 6.0) * Beat;
            Bend += (In.Pose == ETNWKBodyPose::OnFoot ? 60.0 : 30.0) * Beat + 5.0 * Beat * FMath::Sin(TalkPhase * 9.0);
            Roll += Outward * 14.0 * GestureOpen * Beat;
        }
        if (In.Balance.ArmsOut > 0.0)
        {
            // Out and up on the side that is falling away.
            Pitch = FMath::Lerp(Pitch, 14.0, In.Balance.ArmsOut);
            Bend = FMath::Lerp(Bend, 32.0, In.Balance.ArmsOut);
            Roll = FMath::Lerp(Roll, Outward * (48.0 + FMath::Clamp(-SideSign(Side) * In.Balance.LeanRoll, -12.0, 20.0)), In.Balance.ArmsOut);
        }
        Pose.Shoulder[Side] = FRotator(Pitch, 0.0, Roll).Quaternion();
        Pose.Elbow[Side] = FRotator(FMath::Clamp(Bend, 2.0, 140.0), 0.0, 0.0).Quaternion();

        const auto PutPalm = [this, &Pose, Side](const FVector& At, double Alpha)
        {
            const FVector Pole(-0.55, SideSign(Side) * 0.45, -0.7);
            const TNWKLimb::FSolve Arm = TNWKLimb::SolveArm(Pose.Spine.UnrotateVector(At - Pose.ShoulderAt(Body, Side)), Body.UpperArm, Body.Forearm,
                Pose.Spine.UnrotateVector(Pole));
            Pose.Shoulder[Side] = Alpha >= 1.0 ? Arm.Upper : FQuat::Slerp(Pose.Shoulder[Side], Arm.Upper, Alpha);
            Pose.Elbow[Side] = Alpha >= 1.0 ? Arm.Lower : FQuat::Slerp(Pose.Elbow[Side], Arm.Lower, Alpha);
        };
        if (Side == ShieldSide && In.Balance.Shield > 0.01 && !In.bHold[Side])
        {
            FVector Heat = ToFigure(In, In.Balance.ShieldFrom).GetSafeNormal2D();
            Heat.X = FMath::Max(Heat.X, 0.35);
            PutPalm(Pose.NeckAt(Body) + Heat.GetSafeNormal() * 25.0 + FVector(0.0, SideSign(Side) * 4.0, 19.0), In.Balance.Shield);
        }
        if (Grip[Side] > 0.0)
        {
            PutPalm(Target[Side], Grip[Side]);
        }
    }
}

void FTNWKBody::PoseHead(const FTNWKBodyInput& In, double Step, FTNWKFigurePose& Pose)
{
    using namespace TNWKBodyRules;
    // Eyes lead a turn, and rest on whatever the person is told to look at when the neck allows it.
    double WantYaw = GlanceYaw * FMath::Lerp(1.0, 0.45, Moving);
    double WantPitch = GlancePitch;
    double Quick = 6.5;
    if (In.WantedVelocity.SizeSquared2D() > 400.0 || Moving > 0.1)
    {
        const double Turning = FMath::Clamp(TurnRate * 0.12, -24.0, 24.0);
        const double Asked = In.WantedVelocity.SizeSquared2D() > 400.0
            ? FMath::Clamp(FMath::FindDeltaAngleDegrees(In.YawDegrees, In.WantedVelocity.Rotation().Yaw) * 0.5, -40.0, 40.0) : 0.0;
        WantYaw += FMath::Abs(Asked) > FMath::Abs(Turning) ? Asked : Turning;
        Quick = 11.0;
    }
    if (In.bSpeaking || In.bListening)
    {
        WantYaw *= 0.25;
    }
    if (In.bLook)
    {
        const FVector To = ToFigure(In, In.LookAt) - Pose.NeckAt(Body) - FVector(0.0, 0.0, 16.0);
        const FRotator At = To.Rotation();
        const double Away = FMath::Abs(At.Yaw);
        if (To.SizeSquared() > 100.0 && Away < 125.0)
        {
            // Eye contact breaks now and then: a tenth of a glance is still a glance.
            WantYaw = FMath::Clamp(At.Yaw, -76.0, 76.0) + GlanceYaw * 0.12;
            WantPitch = FMath::Clamp(At.Pitch, -42.0, 34.0) + GlancePitch * 0.2;
            Quick = 9.0;
        }
    }
    HeadYaw.Update(WantYaw, Quick, 1.0, Step);
    HeadPitch.Update(WantPitch, Quick, 1.0, Step);

    const double Nod = NodAge > 0.0 && NodAge < 0.5 ? -6.5 * FMath::Sin(UE_DOUBLE_PI * NodAge / 0.5) : 0.0;
    const double Chatter = Talk * (1.5 * FMath::Sin(TalkPhase * 7.3) + 1.2 * FMath::Sin(TalkPhase * 4.1 + 1.0));
    const double Sway = Talk * 3.0 * FMath::Sin(TalkPhase * 1.9);
    const FRotator Head(HeadPitch.Value + Nod + Chatter, HeadYaw.Value + Sway, LeanRight.Value * 0.3 + In.Balance.LeanRoll * 0.4);
    FRotator Neck = (Pose.Spine.Inverse() * Head.Quaternion()).Rotator();
    Neck.Pitch = FMath::Clamp(Neck.Pitch, -45.0, 45.0);
    Neck.Yaw = FMath::Clamp(Neck.Yaw, -76.0, 76.0);
    Neck.Roll = FMath::Clamp(Neck.Roll, -28.0, 28.0);
    Pose.Neck = Neck.Quaternion();
}

void FTNWKBody::PoseLegs(const FTNWKBodyInput& In, FTNWKFigurePose& Pose) const
{
    using namespace TNWKBodyRules;
    for (int32 Side = 0; Side < 2; ++Side)
    {
        if (In.Pose != ETNWKBodyPose::OnFoot)
        {
            const bool bSit = In.Pose == ETNWKBodyPose::Sit;
            Pose.HipLocation[Side] = FVector(0.0, SideSign(Side) * Body.HipHalfWidth, Body.HipHeight);
            Pose.Hip[Side] = (bSit ? FRotator(86.0, 0.0, -SideSign(Side) * 6.0) : FRotator(42.0, 0.0, -SideSign(Side) * 32.0)).Quaternion();
            Pose.Knee[Side] = FRotator(bSit ? -84.0 : -58.0, 0.0, 0.0).Quaternion();
            Pose.Ankle[Side] = FRotator(bSit ? 0.0 : 14.0, 0.0, 0.0).Quaternion();
            continue;
        }
        const FFoot& Foot = Feet[Side];
        const double Turned = FMath::FindDeltaAngleDegrees(In.YawDegrees, Foot.Yaw);
        Pose.HipLocation[Side] = HipAt(Side);
        const FVector Pole = FRotator(0.0, Turned * 0.7, 0.0).Vector();
        FVector ToEnd = ToFigure(In, Foot.End) - Pose.HipLocation[Side];
        const double Asked = ToEnd.Size() / Body.LegLength();
        if (Foot.bSwing && Asked > 0.94)
        {
            // A swinging leg eases towards straight; a knee that locks in one frame reads as a pop.
            ToEnd *= (0.94 + 0.055 * (1.0 - FMath::Exp((0.94 - Asked) / 0.055))) / Asked;
        }
        const TNWKLimb::FSolve Leg = TNWKLimb::SolveLeg(ToEnd, Body.Thigh, Body.Shank, Pole);
        Pose.Hip[Side] = Leg.Upper;
        Pose.Knee[Side] = Leg.Lower;
        if (Body.HasAnkles())
        {
            const FQuat Tilt = FQuat::FindBetweenNormals(FVector::UpVector, FRotator(0.0, In.YawDegrees, 0.0).UnrotateVector(SlopeUnder(Foot)));
            Pose.Ankle[Side] = (Leg.Upper * Leg.Lower).Inverse() * Tilt * FRotator(-Foot.Heel, Turned, 0.0).Quaternion();
        }
    }
}

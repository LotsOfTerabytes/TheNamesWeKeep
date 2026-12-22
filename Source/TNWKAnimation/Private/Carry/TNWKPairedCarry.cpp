// The Names We Keep: unofficial fan concept. Original work.

#include "Carry/TNWKPairedCarry.h"

#include "Locomotion/TNWKMover.h"

namespace TNWKCarryRules
{
    constexpr double LiftSeconds = 0.8;
    constexpr double LowerSeconds = 0.85;
    constexpr double LiftHeight = 24.0;
    /** The load may swing no faster than the far carrier can walk round. */
    constexpr double FastestSwing = 42.0;
    constexpr double SwingGain = 2.4;
    constexpr double SwingEase = 260.0;
    /** The arms take up this much between a carrier and their end. */
    constexpr double Slack = 11.0;
    constexpr double LookAhead = 0.12;
}

void FTNWKPairedCarry::Begin(const FTNWKCarryShape& InShape, const FVector& Middle, double YawDegrees)
{
    Shape = InShape;
    LoadYaw = YawDegrees;
    const FVector Along = FRotator(0.0, YawDegrees, 0.0).Vector();
    Lead = Middle - Along * Shape.CarrierReach;
    Partner = Middle + Along * Shape.CarrierReach;
    LeadVelocity = Expected = FVector::ZeroVector;
    YawRate = PhaseSeconds = Lifted = Gone = Reaction = 0.0;
    ClearSeconds = 1.0;
    bWasStopped = false;
    Tilt.Reset(0.0);
    for (int32 Who = 0; Who < 2; ++Who)
    {
        Floor[Who] = FloorFound[Who] = Middle.Z;
        FloorAskedAt[Who] = FVector(UE_BIG_NUMBER);
    }
    Out = FTNWKCarryOutput();
    Phase = ETNWKCarryPhase::Lifting;
}

void FTNWKPairedCarry::SetDown()
{
    if (Phase == ETNWKCarryPhase::Lifting || Phase == ETNWKCarryPhase::Carried)
    {
        Phase = ETNWKCarryPhase::SettingDown;
        PhaseSeconds = 0.0;
    }
}

FVector FTNWKPairedCarry::MiddleFor(const FVector& LeadAt, double Yaw) const
{
    return LeadAt + FRotator(0.0, Yaw, 0.0).Vector() * Shape.CarrierReach;
}

bool FTNWKPairedCarry::IsFree(const FTNWKCarryInput& In, const FVector& LeadAt, double Yaw, double TiltNow, FName* OutBlocker) const
{
    const FVector Middle = MiddleFor(LeadAt, Yaw);
    for (const FTNWKOpening& Opening : In.Openings)
    {
        if (TNWKFit::Touches(Shape, Middle, Yaw, TiltNow, Opening))
        {
            if (OutBlocker) { *OutBlocker = Opening.OpeningId; }
            return false;
        }
    }
    if (In.Space && In.Space->IsBlocked(Middle, Yaw, FVector(Shape.CarrierReach + 18.0, Shape.WidthAt(TiltNow) * 0.5, Shape.HalfSize.Z)))
    {
        if (OutBlocker) { *OutBlocker = NAME_None; }
        return false;
    }
    return true;
}

const FTNWKCarryOutput& FTNWKPairedCarry::Tick(const FTNWKCarryInput& In)
{
    using namespace TNWKCarryRules;
    Out.bBlockedNow = false;
    Out.bSetDownNow = false;
    Out.SinkSpeed = 0.0;
    const double Step = FMath::Clamp(In.DeltaSeconds, 0.0, 0.05);
    if (Step <= 0.0)
    {
        return Out;
    }

    PhaseSeconds += Step;
    const double LiftedBefore = Lifted;
    switch (Phase)
    {
    case ETNWKCarryPhase::Lifting:
        Lifted = FMath::SmoothStep(0.0, LiftSeconds, PhaseSeconds);
        if (PhaseSeconds >= LiftSeconds) { Phase = ETNWKCarryPhase::Carried; }
        break;
    case ETNWKCarryPhase::SettingDown:
        // From whatever height it had, slowing all the way to the floor. Level first, and nobody is still walking.
        Lifted = FMath::Min(Lifted, 1.0 - FMath::SmoothStep(0.0, LowerSeconds, PhaseSeconds));
        if (PhaseSeconds >= LowerSeconds)
        {
            Lifted = 0.0;
            Phase = ETNWKCarryPhase::Down;
            Out.bSetDownNow = true;
        }
        break;
    default:
        break;
    }
    Out.SinkSpeed = FMath::Max(0.0, (LiftedBefore - Lifted) * LiftHeight / Step);

    const FTNWKLoadFeel Feel = FTNWKLoadFeel::For(In.LoadKg * 0.5, In.LoadSize);
    const bool bMayMove = Phase == ETNWKCarryPhase::Carried || (Phase == ETNWKCarryPhase::Lifting && Lifted > 0.35);
    Reaction = FMath::Max(0.0, Reaction - Step / 0.45);
    FVector Wanted = bMayMove ? FVector(In.WantedVelocity.X, In.WantedVelocity.Y, 0.0).GetClampedToMaxSize(Feel.MaxSpeed) : FVector::ZeroVector;
    const bool bPushing = Wanted.SizeSquared() > 100.0;

    // Turn tilts the load, but never into the frame.
    const double TiltBefore = Tilt.Value;
    Tilt.Update(In.bTurn && Phase == ETNWKCarryPhase::Carried ? Shape.MaxTiltDegrees : 0.0, 7.0, 1.0, Step);
    if (FMath::Abs(Tilt.Value) > FMath::Abs(TiltBefore) && !IsFree(In, Lead, LoadYaw, Tilt.Value, nullptr))
    {
        Tilt.Reset(TiltBefore);
    }

    // The load comes round to where the lead is going, with a weight of its own. Walking backwards does not spin it.
    double WantSwing = 0.0;
    if (bPushing)
    {
        const double Off = FMath::FindDeltaAngleDegrees(LoadYaw, Wanted.Rotation().Yaw);
        WantSwing = FMath::Abs(Off) < 125.0 ? FMath::Clamp(Off * SwingGain, -FastestSwing, FastestSwing) : 0.0;
    }
    YawRate += FMath::Clamp(WantSwing - YawRate, -SwingEase * Step, SwingEase * Step);
    const double Rate = (Wanted.SizeSquared() >= LeadVelocity.SizeSquared() ? 950.0 : 1200.0) * Feel.Quickness;
    LeadVelocity += (Wanted - LeadVelocity).GetClampedToMaxSize(Rate * Step);

    // Move what can be moved: all of it, or along the wall, or only the swing.
    bool bStopped = false;
    FName Blocker;
    const FVector LeadBefore = Lead;
    const double YawBefore = LoadYaw;
    if (IsFree(In, Lead + LeadVelocity * Step, LoadYaw + YawRate * Step, Tilt.Value, &Blocker))
    {
        Lead += LeadVelocity * Step;
        LoadYaw += YawRate * Step;
        // They see the frame coming: the last hand's breadth is taken slowly, and the reaction starts before the knock.
        if (bPushing && !IsFree(In, Lead + LeadVelocity * LookAhead, LoadYaw, Tilt.Value, &Blocker))
        {
            bStopped = true;
            LeadVelocity *= FMath::Exp(-7.0 * Step);
        }
    }
    else
    {
        bStopped = bPushing;
        if (IsFree(In, Lead, LoadYaw + YawRate * Step, Tilt.Value, nullptr))
        {
            LoadYaw += YawRate * Step;
        }
        else
        {
            YawRate = 0.0;
        }
        const FTNWKOpening* Frame = nullptr;
        for (const FTNWKOpening& Opening : In.Openings)
        {
            if (Opening.OpeningId == Blocker) { Frame = &Opening; }
        }
        const double FrameYaw = Frame ? Frame->YawDegrees : 0.0;
        const FVector Through = FRotator(0.0, FrameYaw, 0.0).Vector();
        const FVector Beside = FRotator(0.0, FrameYaw, 0.0).RotateVector(FVector::RightVector);
        const FVector Slides[2] = { Beside * (LeadVelocity | Beside), Through * (LeadVelocity | Through) };
        bool bSlid = false;
        for (const FVector& Slide : Slides)
        {
            if (!bSlid && Slide.SizeSquared() > 16.0 && IsFree(In, Lead + Slide * Step, LoadYaw, Tilt.Value, nullptr))
            {
                Lead += Slide * Step;
                LeadVelocity = Slide;
                bSlid = true;
                // Straightening up in a doorway is not being stopped by it.
                bStopped = Slide.SizeSquared() < 0.3 * Wanted.SizeSquared();
            }
        }
        if (!bSlid && bPushing && Frame && FMath::Abs(Wanted.GetSafeNormal() | Through) > 0.6
            && Shape.WidthAt(Tilt.Value) <= Frame->ClearWidth() && Shape.HeightAt(Tilt.Value) <= Frame->Height)
        {
            // It would go through if it were lined up, so they line it up: square to the opening and over to its middle.
            const FVector Middle = MiddleFor(Lead, LoadYaw);
            const double Square = FMath::Abs(FMath::FindDeltaAngleDegrees(LoadYaw, FrameYaw)) <= 90.0 ? FrameYaw : FrameYaw + 180.0;
            const double Turn = FMath::Clamp(FMath::FindDeltaAngleDegrees(LoadYaw, Square), -22.0 * Step, 22.0 * Step);
            const FVector Over = Beside * FMath::Clamp((Frame->Centre - Middle) | Beside, -35.0 * Step, 35.0 * Step);
            const FVector Back = Wanted.GetSafeNormal() * (-20.0 * Step);
            const FVector Moves[4] = { Over, FVector::ZeroVector, Over + Back, Back };
            for (const FVector& Move : Moves)
            {
                const FVector LeadThere = Middle + Move - FRotator(0.0, LoadYaw + Turn, 0.0).Vector() * Shape.CarrierReach;
                if (!bSlid && (FMath::Abs(Turn) > 0.01 || Over.SizeSquared() > 0.0001) && IsFree(In, LeadThere, LoadYaw + Turn, Tilt.Value, nullptr))
                {
                    LeadVelocity = (LeadThere - Lead) / Step;
                    Lead = LeadThere;
                    LoadYaw += Turn;
                    YawRate = 0.0;
                    bSlid = true;
                }
            }
        }
        if (!bSlid)
        {
            LeadVelocity = FVector::ZeroVector;
        }
    }

    ClearSeconds = bStopped ? 0.0 : ClearSeconds + Step;
    if (bStopped && !bWasStopped)
    {
        Out.bBlockedNow = true;
        Out.BlockedBy = Blocker;
        Reaction = 1.0;
    }
    bWasStopped = bStopped || (bWasStopped && ClearSeconds < 0.4);

    // The partner reads the lead's shoulders: they expect the motion a moment after it starts, then keep up with it.
    const FVector Slot = MiddleFor(Lead, LoadYaw) + FRotator(0.0, LoadYaw, 0.0).Vector() * Shape.CarrierReach;
    const FVector SlotBefore = MiddleFor(LeadBefore, YawBefore) + FRotator(0.0, YawBefore, 0.0).Vector() * Shape.CarrierReach;
    const FVector SlotVelocity = (Slot - SlotBefore) / Step;
    Expected += (SlotVelocity - Expected) * (1.0 - FMath::Exp(-16.0 * Step));
    Partner += Expected * Step;
    Partner += (Slot - Partner) * (1.0 - FMath::Exp(-9.0 * Step));
    const FVector Short = (Slot - Partner).GetClampedToMaxSize(Slack);
    Partner = Slot - Short;
    const double SlotSpeed = SlotVelocity.Size();
    Out.PartnerLag = SlotSpeed > 30.0 ? FMath::Max(0.0, Short | (SlotVelocity / SlotSpeed)) / SlotSpeed : 0.0;

    Gone = FMath::Fmod(Gone + LeadVelocity.Size() * Step, 10000.0);
    Out.Carrier[0].WantedVelocity = Wanted;
    Out.Carrier[1].WantedVelocity = Expected;
    FillOutput(In, Step);
    return Out;
}

void FTNWKPairedCarry::StandOn(const FTNWKCarryInput& In, int32 Who, const FVector& At, double Step)
{
    if (In.Ground && FVector::DistSquared2D(At, FloorAskedAt[Who]) > 100.0)
    {
        FVector Point;
        FVector Normal;
        FloorAskedAt[Who] = At;
        if (In.Ground->FindGround(FVector(At.X, At.Y, FloorFound[Who]), Point, Normal))
        {
            FloorFound[Who] = Point.Z;
        }
    }
    Floor[Who] += (FloorFound[Who] - Floor[Who]) * (1.0 - FMath::Exp(-13.0 * Step));
}

void FTNWKPairedCarry::FillOutput(const FTNWKCarryInput& In, double Step)
{
    using namespace TNWKCarryRules;
    StandOn(In, 0, Lead, Step);
    StandOn(In, 1, Partner, Step);

    // Each end rides on its carrier's steps, half a stride apart, and dips when it is knocked.
    const double Walking = FMath::Clamp(LeadVelocity.Size() / 100.0, 0.0, 1.0) * Lifted;
    const double Dip = 2.5 * Reaction * FMath::Sin(UE_DOUBLE_PI * Reaction) * Lifted;
    double EndZ[2];
    for (int32 Who = 0; Who < 2; ++Who)
    {
        EndZ[Who] = Floor[Who] + Lifted * LiftHeight - Dip + 1.3 * Walking * FMath::Sin(Gone / 50.0 * UE_DOUBLE_PI + Who * 1.7);
    }
    const FVector Middle = MiddleFor(Lead, LoadYaw);
    const double Pitch = FMath::RadiansToDegrees(FMath::Atan2(EndZ[1] - EndZ[0], 2.0 * Shape.HalfSize.X));
    const FQuat Turned = FRotator(Pitch, LoadYaw, Tilt.Value).Quaternion();
    const FVector Grip(Middle.X, Middle.Y, (EndZ[0] + EndZ[1]) * 0.5 + Shape.GripHeight);
    Out.Load = FTransform(Turned, Grip - Turned.RotateVector(FVector(0.0, 0.0, Shape.GripHeight)));
    Out.TiltDegrees = Tilt.Value;
    Out.Phase = Phase;
    Out.bHolding = Phase != ETNWKCarryPhase::Down;

    Out.Carrier[0].Location = FVector(Lead.X, Lead.Y, Floor[0]);
    Out.Carrier[0].YawDegrees = FMath::UnwindDegrees(LoadYaw);
    Out.Carrier[1].Location = FVector(Partner.X, Partner.Y, Floor[1]);
    Out.Carrier[1].YawDegrees = FMath::UnwindDegrees(LoadYaw + 180.0);
    for (int32 Who = 0; Who < 2; ++Who)
    {
        const double End = Who == 0 ? -1.0 : 1.0;
        for (int32 Side = 0; Side < 2; ++Side)
        {
            const double Hand = Side == 0 ? -1.0 : 1.0;
            Out.Carrier[Who].HandAt[Side] = Grip + Turned.RotateVector(FVector(End * (Shape.HalfSize.X - Shape.GripInset), -End * Hand * Shape.GripAside, 0.0));
        }
    }
}

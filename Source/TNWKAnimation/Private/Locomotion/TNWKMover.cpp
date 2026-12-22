// The Names We Keep: unofficial fan concept. Original work.

#include "Locomotion/TNWKMover.h"

#include "Interaction/TNWKInteractableComponent.h"

FTNWKLoadFeel FTNWKLoadFeel::For(double KgHere, ETNWKSizeClass Size)
{
    FTNWKLoadFeel Feel;
    if (KgHere <= 1.5 && Size != ETNWKSizeClass::Person)
    {
        return Feel; // Envelopes and a pin change the hands, not the walk.
    }
    const double Heavy = FMath::Clamp(KgHere / 45.0, 0.0, 1.0);
    Feel.MaxSpeed = FMath::Lerp(330.0, 105.0, FMath::Sqrt(Heavy));
    Feel.Quickness = FMath::Lerp(1.0, 0.45, Heavy);
    Feel.StrideScale = 1.0 - 0.36 * Heavy;
    Feel.StanceScale = 1.0 + 0.5 * Heavy;
    Feel.Crouch = 1.0 + 5.0 * Heavy;
    Feel.LeanBack = 2.0 + 5.0 * Heavy;
    switch (Size)
    {
    case ETNWKSizeClass::Long: Feel.MaxSpeed = FMath::Min(Feel.MaxSpeed, 140.0); break;
    case ETNWKSizeClass::HeavyLong: Feel.MaxSpeed = FMath::Min(Feel.MaxSpeed, 115.0); break;
    case ETNWKSizeClass::Person: Feel.MaxSpeed = FMath::Min(Feel.MaxSpeed, 120.0); break;
    default: break;
    }
    return Feel;
}

FTNWKMoveOutput FTNWKMover::Tick(const FTNWKMoveInput& In)
{
    constexpr double StartRate = 1000.0;   // cm/s^2: a walk is reached in about 0.15 s.
    constexpr double StopRate = 1300.0;
    constexpr double SettleRate = 420.0;   // The gentle last part of a stop on a mark.
    constexpr double TurnWithin = 65.0;    // Closer than this, shuffle and face the mark instead of the path.

    FTNWKMoveOutput Out;
    const double Step = FMath::Clamp(In.DeltaSeconds, 0.0, 0.1);
    const FTNWKLoadFeel Feel = FTNWKLoadFeel::For(In.LoadKg, In.LoadSize);
    if (!bStarted || FVector::Dist2D(In.Location, LastPlace) > 100.0 + LastStep)
    {
        Velocity = FVector::ZeroVector;
        TurnRate = 0.0;
        StuckSeconds = 0.0;
        LastStep = 0.0;
        bStarted = true;
    }
    else if (In.bGoTo && LastStep > 0.2)
    {
        // The last step was asked for but something held the person back.
        const double Short = FVector::Dist2D(In.Location, LastPlace);
        StuckSeconds = Short > LastStep * 0.7 ? StuckSeconds + Step : 0.0;
    }

    FVector To = In.bGoTo ? In.Destination - In.Location : FVector::ZeroVector;
    To.Z = 0.0;
    const double Distance = To.Size();
    const FVector Along = Distance > 0.01 ? To / Distance : FVector::ZeroVector;
    double WantYaw = In.bFace ? In.FaceYawDegrees : In.YawDegrees;
    if (In.bGoTo)
    {
        const double Cruise = FMath::Min(In.Speed, Feel.MaxSpeed);
        double Pace = FMath::Min(Cruise, FMath::Sqrt(2.0 * SettleRate * Feel.Quickness * Distance));
        if (Distance > (In.bFace ? TurnWithin : 8.0))
        {
            WantYaw = Along.Rotation().Yaw;
            // Nobody sets off backwards at full pace: turn first, then stride out.
            const double Off = FMath::Abs(FMath::FindDeltaAngleDegrees(In.YawDegrees, WantYaw));
            Pace *= FMath::GetMappedRangeValueClamped(FVector2D(40.0, 130.0), FVector2D(1.0, 0.25), Off);
        }
        Out.WantedVelocity = Along * Pace;
    }
    else
    {
        Out.WantedVelocity = FVector(In.DesiredVelocity.X, In.DesiredVelocity.Y, 0.0).GetClampedToMaxSize(Feel.MaxSpeed);
        if (!In.bFace && Out.WantedVelocity.SizeSquared() > 25.0)
        {
            WantYaw = Out.WantedVelocity.Rotation().Yaw;
        }
    }

    const FVector Change = Out.WantedVelocity - Velocity;
    const double Rate = (Out.WantedVelocity.SizeSquared() >= Velocity.SizeSquared() ? StartRate : StopRate) * Feel.Quickness;
    Velocity += Change.GetClampedToMaxSize(Rate * Step);

    Out.Location = In.Location + Velocity * Step;
    if (In.bGoTo && (Distance <= FMath::Max(Velocity.Size() * Step, 0.3)))
    {
        Out.Location = FVector(In.Destination.X, In.Destination.Y, In.Location.Z);
        Velocity = FVector::ZeroVector;
    }
    LastStep = FVector::Dist2D(In.Location, Out.Location);
    LastPlace = Out.Location;

    // A critically damped turn: it starts at once, never overshoots and has a top speed a body could manage.
    constexpr double TurnQuickness = 13.0;
    const double TurnOff = FMath::FindDeltaAngleDegrees(In.YawDegrees, WantYaw);
    TurnRate = (TurnRate + TurnQuickness * TurnQuickness * TurnOff * Step) / FMath::Square(1.0 + TurnQuickness * Step);
    const double Fastest = 380.0 * FMath::Lerp(0.5, 1.0, Feel.Quickness);
    TurnRate = FMath::Clamp(TurnRate, -Fastest, Fastest);
    double Turned = TurnRate * Step;
    if (FMath::Abs(TurnOff) < 0.5 && FMath::Abs(TurnRate) < 20.0)
    {
        Turned = TurnOff;
        TurnRate = 0.0;
    }
    Out.YawDegrees = FMath::UnwindDegrees(In.YawDegrees + Turned);

    Out.Velocity = Velocity;
    Out.RemainingCm = In.bGoTo ? FVector::Dist2D(Out.Location, In.Destination) : 0.0;
    Out.bArrived = In.bGoTo && Out.RemainingCm < 0.05 && (!In.bFace || FMath::Abs(FMath::FindDeltaAngleDegrees(Out.YawDegrees, In.FaceYawDegrees)) < 0.5);
    Out.bBlocked = StuckSeconds > 0.6;
    return Out;
}

FTNWKApproachMark FTNWKApproachMark::For(const UTNWKInteractableComponent& Object, const FVector& From, FName SlotId)
{
    FTNWKApproachMark Mark;
    FTransform Place;
    if (Object.FindBestApproachPoint(From, SlotId, Mark.PointId, Place))
    {
        Mark.Location = Place.GetLocation();
        Mark.YawDegrees = Place.Rotator().Yaw;
        Mark.bValid = true;
    }
    return Mark;
}

FTNWKApproachMark FTNWKApproachMark::Facing(const FVector& Target, const FVector& From, double StandOffCm)
{
    FTNWKApproachMark Mark;
    FVector Away = From - Target;
    Away.Z = 0.0;
    const FVector Side = Away.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
    // Already close enough: do not walk backwards to reach a number, only turn.
    const double Stand = FMath::Clamp(Away.Size(), StandOffCm * 0.6, StandOffCm);
    Mark.Location = FVector(Target.X, Target.Y, From.Z) + Side * Stand;
    Mark.YawDegrees = (-Side).Rotation().Yaw;
    Mark.bValid = true;
    return Mark;
}

void FTNWKApproach::Begin(const FTNWKApproachMark& InMark)
{
    Mark = InMark;
    Mover.Reset();
    bActive = InMark.bValid;
}

FTNWKMoveOutput FTNWKApproach::Tick(const FVector& Location, double YawDegrees, double DeltaSeconds, double LoadKg, ETNWKSizeClass LoadSize)
{
    FTNWKMoveInput In;
    In.Location = Location;
    In.YawDegrees = YawDegrees;
    In.DeltaSeconds = DeltaSeconds;
    if (!bActive)
    {
        FTNWKMoveOutput Still;
        Still.Location = Location;
        Still.YawDegrees = YawDegrees;
        Still.bArrived = true;
        return Still;
    }
    In.bGoTo = true;
    In.Destination = Mark.Location;
    In.bFace = true;
    In.FaceYawDegrees = Mark.YawDegrees;
    // Hurry from far off, never dawdle over the last metre.
    In.Speed = FMath::GetMappedRangeValueClamped(FVector2D(120.0, 350.0), FVector2D(165.0, 300.0), FVector::Dist2D(Location, Mark.Location));
    In.LoadKg = LoadKg;
    In.LoadSize = LoadSize;
    const FTNWKMoveOutput Out = Mover.Tick(In);
    bActive = !Out.bArrived && !Out.bBlocked;
    return Out;
}

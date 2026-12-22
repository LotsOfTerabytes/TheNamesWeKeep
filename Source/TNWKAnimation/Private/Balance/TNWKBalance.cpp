// The Names We Keep: unofficial fan concept. Original work.

#include "Balance/TNWKBalance.h"

namespace TNWKBalanceRules
{
    /** sqrt(gravity / height of the weight), for a weight about 95 cm up. */
    constexpr double Tipping = 3.2;
    /** How far the feet can press from under the ankles, cm. */
    constexpr double SupportAhead = 13.0;
    constexpr double SupportBehind = 8.0;
    constexpr double SupportAside = 16.0;
    constexpr double StepTime = 0.24;
    constexpr double LongestStep = 85.0;
    constexpr double FallTime = 0.45;
    constexpr double DownTime = 0.7;
    constexpr double RiseTime = 1.1;
    constexpr double HeatReach = 200.0;
    constexpr double WindThreshold = 0.35;
}

FTNWKBalance::FTNWKBalance(int32 Seed)
    : Random(Seed)
{
}

void FTNWKBalance::Push(const FVector& ImpulseNs, double MassKg, double HeightCm)
{
    using namespace TNWKBalanceRules;
    if (bWasHandsOff || !IsUpright())
    {
        return; // Nobody is knocked about on the ground or inside an authored performance.
    }
    FVector Kick(ImpulseNs.X, ImpulseNs.Y, 0.0);
    Kick *= 100.0 / FMath::Max(MassKg, 20.0);
    const double Given = Kick.Size();
    if (Given < 1.0)
    {
        return;
    }
    // No two people, and no two bumps, answer alike. Strength is left alone so the fall threshold is honest.
    const FVector Skewed = Kick.RotateAngleAxis(Random.FRandRange(-14.0, 14.0), FVector::UpVector);
    Speed += Skewed;
    const double High = FMath::Clamp(HeightCm / 125.0, 0.3, 1.4);
    PendingTrunk += Skewed * High * Random.FRandRange(1.1, 1.6);
    PendingTwist += FMath::Clamp(Given, 0.0, 200.0) * Random.FRandRange(-1.0, 1.0);

    if (Given >= FallSpeed)
    {
        State = ETNWKBalanceState::Falling;
        StateSeconds = 0.0;
        FallTowards = Skewed.GetSafeNormal();
        StepSeconds = 0.0;
        StepLeft = FVector::ZeroVector;
    }
}

FTNWKBalanceOutput FTNWKBalance::Tick(const FTNWKBalanceInput& In)
{
    using namespace TNWKBalanceRules;
    FTNWKBalanceOutput Out;
    const double Step = FMath::Clamp(In.DeltaSeconds, 0.0, 0.05);
    if (Step <= 0.0)
    {
        Out.State = State;
        return Out;
    }
    const FQuat Facing = FRotator(0.0, In.YawDegrees, 0.0).Quaternion();
    if (In.bHandsOff && !bWasHandsOff)
    {
        Offset = Speed = StepLeft = PendingTrunk = FVector::ZeroVector;
        PendingTwist = StepSeconds = StateSeconds = 0.0;
        State = ETNWKBalanceState::Steady;
    }
    bWasHandsOff = In.bHandsOff;
    StateSeconds += Step;

    // The kick reaches the trunk first; springs bring it back with one soft overshoot.
    const FVector TrunkKick = Facing.UnrotateVector(PendingTrunk);
    TrunkForward.Rate += TrunkKick.X;
    TrunkRight.Rate += TrunkKick.Y;
    TrunkTwist.Rate += PendingTwist;
    PendingTrunk = FVector::ZeroVector;
    PendingTwist = 0.0;

    double WantDown = 0.0;
    if (IsUpright())
    {
        // Press the feet to push the weight back; when the point where it would come to rest is outside them, step there.
        const FVector Capture = Offset + Speed / Tipping;
        const FVector Local = Facing.UnrotateVector(Capture);
        const FVector Pressed(FMath::Clamp(Local.X * 1.7, -SupportBehind, SupportAhead), FMath::Clamp(Local.Y * 1.7, -SupportAside, SupportAside), 0.0);
        const bool bUnder = Local.X > -SupportBehind * 1.1 && Local.X < SupportAhead * 1.1 && FMath::Abs(Local.Y) < SupportAside * 1.1;
        const FVector Foot = Facing.RotateVector(Pressed);
        Speed += (Offset - Foot) * (Tipping * Tipping * Step);
        Offset += Speed * Step;

        if (StepSeconds <= 0.0 && !bUnder)
        {
            StepLeft = (Capture * 1.12).GetClampedToMaxSize(LongestStep);
            StepSeconds = StepTime;
            State = ETNWKBalanceState::Stumbling;
            StateSeconds = 0.0;
        }
        if (StepSeconds > 0.0)
        {
            const double Share = FMath::Min(1.0, Step / StepSeconds);
            const FVector Moved = StepLeft * Share;
            StepLeft -= Moved;
            StepSeconds -= Step;
            Offset -= Moved;
            Out.RootVelocity = Moved / Step;
        }
        else if (Offset.SizeSquared() < 1.0 && Speed.SizeSquared() < 16.0 && FMath::Abs(TrunkForward.Value) + FMath::Abs(TrunkRight.Value) < 1.0)
        {
            State = ETNWKBalanceState::Steady;
        }
        else if (State != ETNWKBalanceState::Stumbling || StateSeconds > StepTime + 0.15)
        {
            State = ETNWKBalanceState::Swaying;
        }
        Offset = Offset.GetClampedToMaxSize(45.0);
    }
    else
    {
        Speed = Speed.GetClampedToMaxSize(FallSpeed) * FMath::Exp(-5.0 * Step);
        Offset *= FMath::Exp(-6.0 * Step);
        Out.RootVelocity = Speed * 0.6;
        if (State == ETNWKBalanceState::Falling)
        {
            WantDown = 1.0;
            if (StateSeconds > FallTime) { State = ETNWKBalanceState::Down; StateSeconds = 0.0; }
        }
        else if (State == ETNWKBalanceState::Down)
        {
            WantDown = 1.0;
            Out.RootVelocity = FVector::ZeroVector;
            if (StateSeconds > DownTime) { State = ETNWKBalanceState::Rising; StateSeconds = 0.0; }
        }
        else
        {
            Out.RootVelocity = FVector::ZeroVector;
            WantDown = 1.0 - FMath::SmoothStep(0.0, RiseTime, StateSeconds);
            if (StateSeconds > RiseTime)
            {
                State = ETNWKBalanceState::Steady;
                StateSeconds = 0.0;
                Offset = Speed = FVector::ZeroVector;
            }
        }
    }

    DownAmount.Update(WantDown, 11.0, 1.0, Step);
    TrunkForward.Update(0.0, 8.5, 0.55, Step);
    TrunkRight.Update(0.0, 8.5, 0.55, Step);
    TrunkTwist.Update(0.0, 8.0, 0.6, Step);

    const FVector LocalOffset = Facing.UnrotateVector(Offset);
    const FVector LocalFall = Facing.UnrotateVector(FallTowards);
    const double Fallen = FMath::Clamp(DownAmount.Value, 0.0, 1.0);
    // The weight tips the trunk with it (about half a degree a centimetre).
    double Forward = TrunkForward.Value + LocalOffset.X * 0.45;
    double Right = TrunkRight.Value + LocalOffset.Y * 0.45;

    // Leaning into a wind the body can feel, away from nothing.
    const double WindStrength = FMath::Min(In.Wind.Size2D(), 1.0);
    if (WindStrength > WindThreshold && !In.bHandsOff)
    {
        const FVector Into = Facing.UnrotateVector(-In.Wind.GetSafeNormal2D());
        const double Hard = (WindStrength - WindThreshold) / (1.0 - WindThreshold);
        Forward += Into.X * (3.0 + 9.0 * Hard);
        Right += Into.Y * (2.0 + 6.0 * Hard);
    }

    // Pushed back, someone sits down hard; pushed forward, they go down on their knees.
    Forward = FMath::Lerp(FMath::Clamp(Forward, -26.0, 30.0), LocalFall.X > 0.2 ? 34.0 : -10.0, Fallen);
    Right = FMath::Lerp(FMath::Clamp(Right, -26.0, 26.0), LocalFall.Y * 10.0, Fallen);
    Out.LeanPitch = -Forward;
    Out.LeanRoll = Right;
    Out.Twist = FMath::Clamp(TrunkTwist.Value, -16.0, 16.0);
    Out.HipOffset = FVector(FMath::Clamp(LocalOffset.X * 0.5, -12.0, 12.0), FMath::Clamp(LocalOffset.Y * 0.5, -12.0, 12.0), 0.0) * (1.0 - Fallen);
    Out.Down = Fallen;
    Out.Crouch = 54.0 * Fallen + (State == ETNWKBalanceState::Stumbling ? 5.0 : 0.0) * (1.0 - Fallen);

    const double Tipped = FMath::Clamp((Offset.Size() + Speed.Size() / Tipping) / 30.0, 0.0, 1.0);
    ArmsOut.Update(In.bHandsOff ? 0.0 : FMath::Max(Tipped, Fallen * 0.6), 14.0, 0.8, Step);
    Out.ArmsOut = FMath::Clamp(ArmsOut.Value, 0.0, 1.0);

    const bool bTooHot = In.bHeat && !In.bHandsOff && FVector::Dist2D(In.HeatFrom, In.Location) < HeatReach;
    Shield.Update(bTooHot ? 1.0 : 0.0, 8.0, 1.0, Step);
    Out.Shield = FMath::Clamp(Shield.Value, 0.0, 1.0);
    Out.ShieldFrom = In.HeatFrom;

    Out.State = State;
    switch (State)
    {
    case ETNWKBalanceState::Stumbling: Out.Control = 0.6; break;
    case ETNWKBalanceState::Falling:
    case ETNWKBalanceState::Down: Out.Control = 0.0; break;
    case ETNWKBalanceState::Rising: Out.Control = FMath::SmoothStep(RiseTime * 0.6, RiseTime, StateSeconds); break;
    default: break;
    }
    return Out;
}

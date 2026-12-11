#include "Horse/TNWKHorseGaitStateMachine.h"

namespace TNWKHorseGait
{
    /** Order of the forward gaits; Stand is 0. Stop, Back and Rear have no rank. */
    static int32 Rank(ETNWKHorseGait Gait)
    {
        switch (Gait)
        {
        case ETNWKHorseGait::Walk:   return 1;
        case ETNWKHorseGait::Trot:   return 2;
        case ETNWKHorseGait::Canter: return 3;
        case ETNWKHorseGait::Gallop: return 4;
        default:                     return 0;
        }
    }

    static ETNWKHorseGait FromRank(int32 InRank)
    {
        switch (InRank)
        {
        case 1:  return ETNWKHorseGait::Walk;
        case 2:  return ETNWKHorseGait::Trot;
        case 3:  return ETNWKHorseGait::Canter;
        case 4:  return ETNWKHorseGait::Gallop;
        default: return ETNWKHorseGait::Stand;
        }
    }
}

// --- Posture and gait data ---

FTNWKRiderPostureTarget FTNWKRiderPostureTarget::Sanitised() const
{
    FTNWKRiderPostureTarget Result = *this;
    Result.PelvisOffsetCm = PelvisOffsetCm.GetClampedToMaxSize(MaxPelvisOffsetCm);
    Result.LeanIntoTurnScale = FMath::Clamp(LeanIntoTurnScale, 0.0f, 1.0f);
    Result.SlopeCompensation = FMath::Clamp(SlopeCompensation, 0.0f, 1.0f);
    Result.HandsForwardCm = FMath::Max(0.0f, HandsForwardCm);
    return Result;
}

FTNWKGaitSettings FTNWKGaitSettings::MakeDefault(ETNWKHorseGait Gait)
{
    // Proposed starting values (US-HOR-01 technical approach): walk 1.7, trot 3.5, canter 6.0,
    // gallop 13 m/s, tuned later so a no-stop canter from Mercy to Riggs Station takes
    // 8 minutes (MAP_DESIGN.html ride-time targets). Every value is data.
    FTNWKGaitSettings S;
    S.Gait = Gait;
    FTNWKRiderPostureTarget& P = S.RiderPosture;
    switch (Gait)
    {
    case ETNWKHorseGait::Stand:
        S.SpeedMetresPerSecond = 0.0f; S.AccelerationMetresPerSecondSquared = 1.5f; S.BrakingMetresPerSecondSquared = 4.0f;
        S.TurnRateDegreesPerSecond = 60.0f; S.PaceThreshold = 0.0f; S.MinDwellSeconds = 0.2f; S.StaminaRatePerSecond = 0.03f;
        P.TorsoPitchDegrees = 0.0f; P.LeanIntoTurnScale = 0.2f; P.HandsForwardCm = 0.0f;
        break;
    case ETNWKHorseGait::Walk:
        S.SpeedMetresPerSecond = 1.7f; S.AccelerationMetresPerSecondSquared = 1.5f; S.BrakingMetresPerSecondSquared = 3.0f;
        S.TurnRateDegreesPerSecond = 90.0f; S.PaceThreshold = 0.05f; S.MinDwellSeconds = 0.4f; S.StaminaRatePerSecond = 0.02f;
        P.TorsoPitchDegrees = 3.0f; P.LeanIntoTurnScale = 0.3f; P.HandsForwardCm = 2.0f;
        break;
    case ETNWKHorseGait::Trot:
        S.SpeedMetresPerSecond = 3.5f; S.AccelerationMetresPerSecondSquared = 2.5f; S.BrakingMetresPerSecondSquared = 4.0f;
        S.TurnRateDegreesPerSecond = 80.0f; S.PaceThreshold = 0.35f; S.MinDwellSeconds = 0.5f; S.StaminaRatePerSecond = 0.005f;
        // A sitting trot: the pelvis stays in the saddle (criterion 3), so no posting rise.
        P.TorsoPitchDegrees = 6.0f; P.LeanIntoTurnScale = 0.5f; P.HandsForwardCm = 5.0f;
        break;
    case ETNWKHorseGait::Canter:
        S.SpeedMetresPerSecond = 6.0f; S.AccelerationMetresPerSecondSquared = 3.0f; S.BrakingMetresPerSecondSquared = 5.0f;
        S.TurnRateDegreesPerSecond = 65.0f; S.PaceThreshold = 0.65f; S.MinDwellSeconds = 0.6f; S.StaminaRatePerSecond = -0.002f;
        P.TorsoPitchDegrees = 10.0f; P.LeanIntoTurnScale = 0.7f; P.HandsForwardCm = 8.0f;
        break;
    case ETNWKHorseGait::Gallop:
        S.SpeedMetresPerSecond = 13.0f; S.AccelerationMetresPerSecondSquared = 3.5f; S.BrakingMetresPerSecondSquared = 6.0f;
        S.TurnRateDegreesPerSecond = 45.0f; S.PaceThreshold = 0.9f; S.MinDwellSeconds = 0.8f; S.StaminaRatePerSecond = -0.008f;
        P.PelvisOffsetCm = FVector(0.0f, 0.0f, 1.0f); P.TorsoPitchDegrees = 18.0f; P.LeanIntoTurnScale = 0.85f; P.HandsForwardCm = 14.0f;
        break;
    case ETNWKHorseGait::Stop:
        S.SpeedMetresPerSecond = 0.0f; S.AccelerationMetresPerSecondSquared = 1.0f; S.BrakingMetresPerSecondSquared = 7.0f;
        S.TurnRateDegreesPerSecond = 30.0f; S.PaceThreshold = 0.0f; S.MinDwellSeconds = 0.0f; S.StaminaRatePerSecond = 0.01f;
        P.TorsoPitchDegrees = -8.0f; P.LeanIntoTurnScale = 0.2f; P.HandsForwardCm = 0.0f; P.SlopeCompensation = 0.8f;
        break;
    case ETNWKHorseGait::Back:
        S.SpeedMetresPerSecond = 0.8f; S.AccelerationMetresPerSecondSquared = 1.0f; S.BrakingMetresPerSecondSquared = 3.0f;
        S.TurnRateDegreesPerSecond = 30.0f; S.PaceThreshold = 0.0f; S.MinDwellSeconds = 0.5f; S.StaminaRatePerSecond = 0.01f;
        P.TorsoPitchDegrees = -4.0f; P.LeanIntoTurnScale = 0.1f; P.HandsForwardCm = 0.0f;
        break;
    case ETNWKHorseGait::Rear:
        S.SpeedMetresPerSecond = 0.0f; S.AccelerationMetresPerSecondSquared = 1.0f; S.BrakingMetresPerSecondSquared = 8.0f;
        S.TurnRateDegreesPerSecond = 0.0f; S.PaceThreshold = 0.0f; S.MinDwellSeconds = 0.0f; S.StaminaRatePerSecond = -0.01f;
        // The rider folds forward onto the neck; the seat holds, the torso does the work.
        P.TorsoPitchDegrees = 25.0f; P.LeanIntoTurnScale = 0.0f; P.HandsForwardCm = 15.0f; P.SlopeCompensation = 0.0f;
        break;
    }
    return S;
}

FTNWKGaitSettings FTNWKHorseGaitTable::Get(ETNWKHorseGait Gait) const
{
    for (const FTNWKGaitSettings& Settings : Gaits)
    {
        if (Settings.Gait == Gait)
        {
            FTNWKGaitSettings Result = Settings;
            Result.RiderPosture = Settings.RiderPosture.Sanitised();
            return Result;
        }
    }
    return FTNWKGaitSettings::MakeDefault(Gait);
}

FTNWKHorseGaitTable FTNWKHorseGaitTable::MakeDefault()
{
    FTNWKHorseGaitTable Table;
    const ETNWKHorseGait All[] = {
        ETNWKHorseGait::Stand, ETNWKHorseGait::Walk, ETNWKHorseGait::Trot, ETNWKHorseGait::Canter,
        ETNWKHorseGait::Gallop, ETNWKHorseGait::Stop, ETNWKHorseGait::Back, ETNWKHorseGait::Rear };
    for (ETNWKHorseGait Gait : All)
    {
        Table.Gaits.Add(FTNWKGaitSettings::MakeDefault(Gait));
    }
    return Table;
}

// --- State machine ---

FTNWKGaitStateMachine::FTNWKGaitStateMachine()
    : Table(FTNWKHorseGaitTable::MakeDefault())
{
}

FTNWKGaitStateMachine::FTNWKGaitStateMachine(const FTNWKHorseGaitTable& InTable)
    : Table(InTable)
{
}

void FTNWKGaitStateMachine::SetTable(const FTNWKHorseGaitTable& InTable)
{
    Table = InTable;
}

void FTNWKGaitStateMachine::Reset(ETNWKHorseGait InGait)
{
    Gait = InGait;
    PreviousGait = InGait;
    TimeInGait = 0.0f;
}

bool FTNWKGaitStateMachine::IsForwardGait(ETNWKHorseGait InGait)
{
    return TNWKHorseGait::Rank(InGait) > 0;
}

void FTNWKGaitStateMachine::EnterGait(ETNWKHorseGait NewGait)
{
    if (NewGait == Gait)
    {
        return;
    }
    PreviousGait = Gait;
    Gait = NewGait;
    TimeInGait = 0.0f;
}

ETNWKHorseGait FTNWKGaitStateMachine::StepToward(ETNWKHorseGait Current, ETNWKHorseGait Desired)
{
    const int32 From = TNWKHorseGait::Rank(Current);
    const int32 To = TNWKHorseGait::Rank(Desired);
    if (To > From)
    {
        return TNWKHorseGait::FromRank(From + 1);
    }
    if (To < From)
    {
        return TNWKHorseGait::FromRank(FMath::Max(1, From - 1));
    }
    return Current;
}

ETNWKHorseGait FTNWKGaitStateMachine::DesiredGaitForPace(float PaceIntent, ETNWKHorseGait Current, bool bGallopAllowed) const
{
    const float Pace = FMath::Clamp(PaceIntent, 0.0f, 1.0f);
    if (Pace <= 0.0f)
    {
        return ETNWKHorseGait::Stand;
    }

    ETNWKHorseGait Raw = ETNWKHorseGait::Stand;
    const ETNWKHorseGait Forward[] = { ETNWKHorseGait::Walk, ETNWKHorseGait::Trot, ETNWKHorseGait::Canter, ETNWKHorseGait::Gallop };
    for (ETNWKHorseGait Candidate : Forward)
    {
        if (Pace >= Table.Get(Candidate).PaceThreshold)
        {
            Raw = Candidate;
        }
    }
    if (!bGallopAllowed && Raw == ETNWKHorseGait::Gallop)
    {
        Raw = ETNWKHorseGait::Canter;
    }

    // Hysteresis: hold the current gait until pace falls clearly below its threshold.
    if (IsForwardGait(Current))
    {
        const ETNWKHorseGait Held = (!bGallopAllowed && Current == ETNWKHorseGait::Gallop) ? ETNWKHorseGait::Canter : Current;
        if (TNWKHorseGait::Rank(Raw) < TNWKHorseGait::Rank(Held)
            && Pace >= Table.Get(Held).PaceThreshold - Table.PaceHysteresis)
        {
            return Held;
        }
    }
    return Raw;
}

ETNWKHorseGait FTNWKGaitStateMachine::Advance(const FTNWKGaitInput& Input, float DeltaSeconds)
{
    TimeInGait += FMath::Max(0.0f, DeltaSeconds);
    const float Speed = FMath::Abs(Input.ForwardSpeedMetresPerSecond);
    const float StandSpeed = Table.StandSpeedMetresPerSecond;

    // A rear plays out in full and ignores input.
    if (Gait == ETNWKHorseGait::Rear)
    {
        if (TimeInGait >= Table.RearDurationSeconds)
        {
            EnterGait(Speed <= StandSpeed ? ETNWKHorseGait::Stand : ETNWKHorseGait::Stop);
        }
        return Gait;
    }

    if (Input.bRearRequested)
    {
        const bool bCanRear = Gait == ETNWKHorseGait::Stand || Gait == ETNWKHorseGait::Stop
            || Gait == ETNWKHorseGait::Walk || Gait == ETNWKHorseGait::Trot || Gait == ETNWKHorseGait::Back;
        if (bCanRear)
        {
            EnterGait(ETNWKHorseGait::Rear);
            return Gait;
        }
    }

    switch (Gait)
    {
    case ETNWKHorseGait::Stand:
    {
        const ETNWKHorseGait Desired = DesiredGaitForPace(Input.PaceIntent, Gait, Input.bGallopAllowed);
        if (Desired != ETNWKHorseGait::Stand)
        {
            EnterGait(ETNWKHorseGait::Walk);
        }
        else if (Input.bBackIntent && Speed <= StandSpeed)
        {
            EnterGait(ETNWKHorseGait::Back);
        }
        break;
    }
    case ETNWKHorseGait::Back:
        if (!Input.bBackIntent || Input.PaceIntent > 0.0f)
        {
            EnterGait(ETNWKHorseGait::Stand);
        }
        break;

    case ETNWKHorseGait::Stop:
    {
        const ETNWKHorseGait Desired = DesiredGaitForPace(Input.PaceIntent, ETNWKHorseGait::Stand, Input.bGallopAllowed);
        if (Desired != ETNWKHorseGait::Stand)
        {
            EnterGait(ETNWKHorseGait::Walk);
        }
        else if (Speed <= StandSpeed)
        {
            EnterGait(ETNWKHorseGait::Stand);
        }
        break;
    }
    case ETNWKHorseGait::Walk:
    case ETNWKHorseGait::Trot:
    case ETNWKHorseGait::Canter:
    case ETNWKHorseGait::Gallop:
    {
        if (Gait == ETNWKHorseGait::Gallop && !Input.bGallopAllowed)
        {
            EnterGait(ETNWKHorseGait::Canter);
            break;
        }
        const ETNWKHorseGait Desired = DesiredGaitForPace(Input.PaceIntent, Gait, Input.bGallopAllowed);
        if (Desired == ETNWKHorseGait::Stand)
        {
            EnterGait(ETNWKHorseGait::Stop);
        }
        else if (Desired != Gait && TimeInGait >= Table.Get(Gait).MinDwellSeconds)
        {
            EnterGait(StepToward(Gait, Desired));
        }
        break;
    }
    default:
        break;
    }
    return Gait;
}

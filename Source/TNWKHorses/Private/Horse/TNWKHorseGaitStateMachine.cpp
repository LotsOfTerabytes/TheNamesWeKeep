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

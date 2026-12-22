// The Names We Keep: an unofficial fan concept. Original work.

#include "Companions/TNWKEssentialRules.h"

double FTNWKEscapeRoute::Length(const FVector& From) const
{
    double Total = 0.0;
    FVector At = From;
    for (const FVector& Point : Points)
    {
        Total += FVector::Dist2D(At, Point);
        At = Point;
    }
    return Total;
}

FTNWKEssentialRules::FTNWKEssentialRules()
{
    // world-state/data/world.json, "people". The player's own fall is the player's, not this class's.
    for (const TCHAR* Id : { TEXT("nell"), TEXT("bea"), TEXT("rosa"), TEXT("nathan"), TEXT("june"), TEXT("archie"), TEXT("tom"), TEXT("silas"), TEXT("bertha"), TEXT("pike"), TEXT("dane"), TEXT("harker") })
    {
        Protected.Add(FName(Id), FName(TEXT("principal")));
    }
    for (const TCHAR* Id : { TEXT("greta"), TEXT("anders"), TEXT("walt"), TEXT("ida"), TEXT("lucy") })
    {
        Protected.Add(FName(Id), FName(TEXT("resident")));
    }
    Protected.Add(FName(TEXT("amos")), FName(TEXT("player")));
}

void FTNWKEssentialRules::SetProtection(FName PersonId, FName Protection)
{
    if (Protection.IsNone())
    {
        Protected.Remove(PersonId);
    }
    else
    {
        Protected.Add(PersonId, Protection);
    }
}

void FTNWKEssentialRules::SetRequired(FName PersonId, bool bRequired)
{
    if (bRequired)
    {
        Required.Add(PersonId);
    }
    else
    {
        Required.Remove(PersonId);
    }
}

void FTNWKEssentialRules::SetGone(FName PersonId)
{
    Gone.Add(PersonId);
}

bool FTNWKEssentialRules::IsProtected(FName PersonId) const
{
    return Protected.Contains(PersonId) && !Gone.Contains(PersonId);
}

bool FTNWKEssentialRules::IsEssential(FName PersonId) const
{
    if (Gone.Contains(PersonId))
    {
        return false;
    }
    const FName* Protection = Protected.Find(PersonId);
    return Required.Contains(PersonId) || (Protection != nullptr && *Protection != FName(TEXT("player")));
}

void FTNWKEssentialRules::BeginEncounter(FName EncounterId)
{
    if (Encounter != EncounterId)
    {
        Encounter = EncounterId;
        Left.Reset();
    }
}

ETNWKHarmOutcome FTNWKEssentialRules::Decide(const FTNWKHarm& Harm, const FTNWKCombatSpaces& Spaces, TFunctionRef<bool(const FVector&)> IsHidden, FTNWKEscapeRoute& OutRoute)
{
    OutRoute = FTNWKEscapeRoute();
    if (!IsEssential(Harm.PersonId))
    {
        return ETNWKHarmOutcome::Ordinary;
    }
    if (Harm.bBump)
    {
        return ETNWKHarmOutcome::Nothing;
    }
    if (Harm.bByPlayer)
    {
        // Any blow, not only a fatal one. In a mission from its checkpoint, otherwise from the last safe place.
        return Harm.bMissionRunning ? ETNWKHarmOutcome::RestartCheckpoint : ETNWKHarmOutcome::RestartLastSafe;
    }
    if (!Harm.bLethal)
    {
        return ETNWKHarmOutcome::Hurt;
    }
    BeginEncounter(Harm.EncounterId);
    if (Harm.PersonId == FTNWKCombatSpaces::ChildId())
    {
        return ETNWKHarmOutcome::RestartLastSafe; // He should not have been there; nobody sees it happen.
    }
    const ETNWKHarmOutcome Restart = Harm.bMissionRunning ? ETNWKHarmOutcome::RestartCheckpoint : ETNWKHarmOutcome::RestartLastSafe;
    if (Harm.bEscort || HasLeft(Harm.PersonId) || !ChooseRoute(Harm.Location, Spaces, IsHidden, OutRoute))
    {
        return Restart;
    }
    Left.Add(Harm.PersonId);
    return ETNWKHarmOutcome::Escape;
}

bool FTNWKEssentialRules::ChooseRoute(const FVector& From, const FTNWKCombatSpaces& Spaces, TFunctionRef<bool(const FVector&)> IsHidden, FTNWKEscapeRoute& OutRoute) const
{
    double BestSeconds = EscapeSeconds;
    bool bFound = false;
    const auto Consider = [&](const FTNWKEscapeRoute& Route)
    {
        if (Route.Points.Num() == 0)
        {
            return;
        }
        const double Seconds = Route.Length(From) / (Route.bByHorse ? HorseSpeed : HelpedSpeed);
        if (Seconds <= BestSeconds && !Spaces.IsInside(Route.Points.Last()) && IsHidden(Route.Points.Last()))
        {
            BestSeconds = Seconds;
            OutRoute = Route;
            bFound = true;
        }
    };
    for (const FTNWKEscapeRoute& Route : Routes)
    {
        Consider(Route);
    }
    if (bFound)
    {
        return true; // Gameplay's own way out, whenever one serves.
    }
    for (int32 Bearing = 0; Bearing < 16; ++Bearing)
    {
        const double Angle = UE_DOUBLE_TWO_PI * Bearing / 16.0;
        const FVector Way(FMath::Cos(Angle), FMath::Sin(Angle), 0.0);
        for (const double Distance : { 700.0, 1300.0, 1950.0 })
        {
            FTNWKEscapeRoute Route;
            Route.Points.Add(From + Way * Distance);
            Consider(Route);
        }
    }
    return bFound;
}

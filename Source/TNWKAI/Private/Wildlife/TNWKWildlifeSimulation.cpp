// The Names We Keep: an unofficial fan concept. Original work.

#include "Wildlife/TNWKWildlifeSimulation.h"

#include "Misc/Crc.h"
#include "Wildlife/TNWKWildlifeTable.h"

namespace
{
    constexpr double WildNearRadius = 12000.0;
    constexpr double WildMidRadius = 40000.0;

    FVector WildDirection(float YawDegrees)
    {
        const double Radians = FMath::DegreesToRadians(static_cast<double>(YawDegrees));
        return FVector(FMath::Cos(Radians), FMath::Sin(Radians), 0.0);
    }

    float WildYawTo(const FVector& From, const FVector& To)
    {
        return static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(To.Y - From.Y, To.X - From.X)));
    }

    /** Turns Current towards Target by at most Step degrees. */
    float WildTurn(float Current, float Target, float Step)
    {
        const float Delta = FMath::FindDeltaAngleDegrees(Current, Target);
        return FRotator::NormalizeAxis(Current + FMath::Clamp(Delta, -Step, Step));
    }

    bool WildIsAlive(ETNWKWildlifeState State)
    {
        return State != ETNWKWildlifeState::Dying && State != ETNWKWildlifeState::Dead;
    }

    double WildNoiseRadius(ETNWKWildlifeNoise Kind)
    {
        switch (Kind)
        {
        case ETNWKWildlifeNoise::Gunshot: return FTNWKWildlifeSimulation::GunshotRadius;
        case ETNWKWildlifeNoise::Train: return 12000.0;
        case ETNWKWildlifeNoise::Fire: return 6000.0;
        case ETNWKWildlifeNoise::Wagon: return 4500.0;
        default: return 3500.0;
        }
    }

    /** Not seen beyond this, and so removed. Always further than it is drawn. */
    double WildForgetDistance(const FTNWKWildlifeSpecies& Row)
    {
        return Row.DrawDistance * 1.3 + 3000.0;
    }
}

FTNWKWildlifeSimulation::FTNWKWildlifeSimulation()
{
    Agents.Reserve(AgentCapacity);
    Groups.SetNum(GroupCapacity);
    Events.Reserve(GroupCapacity);
    Kills.Reserve(32);
    Noises.Reserve(8);
    Random.Initialize(Settings.Seed);
    SetSpecies(TNWK::Wildlife::DefaultSpecies());
}

// ---- Setup ---------------------------------------------------------------------------------------

void FTNWKWildlifeSimulation::SetSpecies(TConstArrayView<FTNWKWildlifeSpecies> InSpecies)
{
    Clear();
    Species.Reset();
    for (const FTNWKWildlifeSpecies& Row : InSpecies)
    {
        if (Species.Num() < MaxSpecies)
        {
            Species.Add(Row);
        }
    }
}

void FTNWKWildlifeSimulation::SetSettings(const FTNWKWildlifeSettings& InSettings)
{
    if (InSettings.Seed != Settings.Seed)
    {
        Random.Initialize(InSettings.Seed);
    }
    Settings = InSettings;
    Settings.MaxGroups = FMath::Clamp(Settings.MaxGroups, 0, GroupCapacity);
    Settings.MaxAgents = FMath::Clamp(Settings.MaxAgents, 0, AgentCapacity);
    Settings.MaxNearAgents = FMath::Clamp(Settings.MaxNearAgents, 0, 32);
    Settings.SpawnInterval = FMath::Max(Settings.SpawnInterval, 0.05f);
}

int32 FTNWKWildlifeSimulation::AddArea(const FTNWKWildlifeArea& Area)
{
    return Areas.Add(Area);
}

void FTNWKWildlifeSimulation::ClearAreas()
{
    for (int32 Index = 0; Index < Groups.Num(); ++Index)
    {
        if (Groups[Index].bActive && Groups[Index].Area != INDEX_NONE)
        {
            RemoveGroup(Index);
        }
    }
    Areas.Reset();
}

void FTNWKWildlifeSimulation::SetExclusion(const FTNWKWildlifeExclusion& Exclusion)
{
    FTNWKWildlifeExclusion* Found = Exclusions.FindByPredicate([&Exclusion](const FTNWKWildlifeExclusion& Other) { return Other.Id == Exclusion.Id; });
    if (Found != nullptr)
    {
        *Found = Exclusion;
    }
    else
    {
        Exclusions.Add(Exclusion);
    }
    for (int32 Index = Agents.Num() - 1; Index >= 0; --Index)
    {
        // Removing a whole group shifts the array, so look the index up again each time.
        if (Agents.IsValidIndex(Index) && IsExcluded(Agents[Index].Position, Agents[Index].Position.Z - Agents[Index].GroundZ))
        {
            RemoveGroup(Agents[Index].Group);
            Index = Agents.Num();
        }
    }
    for (FTNWKWildlifeGroup& Group : Groups)
    {
        if (Group.bActive && Group.Area == INDEX_NONE && Group.State != ETNWKWildlifeState::Landing && IsExcluded(Group.Home))
        {
            Group.Home = Group.Centroid; // They were on their way there.
        }
    }
}

bool FTNWKWildlifeSimulation::RemoveExclusion(FName Id)
{
    return Exclusions.RemoveAll([Id](const FTNWKWildlifeExclusion& Other) { return Other.Id == Id; }) > 0;
}

bool FTNWKWildlifeSimulation::IsExcluded(const FVector& Point, double HeightAboveGround, double Margin) const
{
    for (const FTNWKWildlifeExclusion& Exclusion : Exclusions)
    {
        if (HeightAboveGround < Exclusion.Height && FVector::DistSquared2D(Point, Exclusion.Centre) < FMath::Square(Exclusion.Radius + Margin))
        {
            return true;
        }
    }
    return false;
}

void FTNWKWildlifeSimulation::Clear()
{
    Agents.Reset();
    for (FTNWKWildlifeGroup& Group : Groups)
    {
        Group = FTNWKWildlifeGroup();
    }
    Noises.Reset();
    Events.Reset();
}

void FTNWKWildlifeSimulation::RestoreKills(TConstArrayView<FTNWKWildlifeKill> InKills)
{
    Kills.Reset();
    Kills.Append(InKills.GetData(), InKills.Num());
}

void FTNWKWildlifeSimulation::ReportNoise(ETNWKWildlifeNoise Kind, const FVector& Location)
{
    if (Noises.Num() < 8)
    {
        FNoise& Noise = Noises.AddDefaulted_GetRef();
        Noise.Kind = Kind;
        Noise.Location = Location;
    }
}

// ---- Step ----------------------------------------------------------------------------------------

void FTNWKWildlifeSimulation::Step(float DeltaSeconds, const FTNWKWildlifeContext& Context)
{
    Events.Reset();
    if (DeltaSeconds <= 0.0f)
    {
        return;
    }
    // A hitch must not throw anyone across the meadow.
    const float Delta = FMath::Min(DeltaSeconds, 0.1f);
    ProbesLeft = Settings.MaxGroundProbesPerStep;

    for (int32 Index = Kills.Num() - 1; Index >= 0; --Index)
    {
        Kills[Index].SecondsAgo += DeltaSeconds;
        if (Kills[Index].SecondsAgo > KillMemorySeconds)
        {
            Kills.RemoveAtSwap(Index, EAllowShrinking::No);
        }
    }

    MeasureGroups(Context);
    TierIn -= Delta;
    if (TierIn <= 0.0f)
    {
        TierIn = 0.25f;
        AssignTiers(Context);
    }
    HearNoises();

    for (int32 Index = 0; Index < Groups.Num(); ++Index)
    {
        FTNWKWildlifeGroup& Group = Groups[Index];
        if (!Group.bActive)
        {
            continue;
        }
        Group.StateTime += Delta;
        Group.FearIn -= Delta;
        Group.RetargetIn -= Delta;
        if (Group.State == ETNWKWildlifeState::Fleeing)
        {
            Group.FleeLeft -= Species[Group.Species].RunSpeed * Delta;
        }
        if (Group.State == ETNWKWildlifeState::Flying || Group.State == ETNWKWildlifeState::Landing)
        {
            MoveFlock(Group, Delta);
        }
        Group.ThinkIn -= Delta;
        if (Group.ThinkIn <= 0.0f)
        {
            const bool bQuiet = Context.bCombat && FVector::DistSquared2D(Group.Centroid, Context.CombatLocation) < FMath::Square(CombatQuietRadius);
            const float Every = bQuiet || Group.NearestToPlayer > WildMidRadius ? 1.0f : Group.NearestToPlayer > WildNearRadius ? 0.25f : 0.1f;
            Think(Index, Every - Group.ThinkIn, Context);
            Group.ThinkIn = Every;
        }
    }

    for (FTNWKWildlifeAgent& Agent : Agents)
    {
        UpdateAgent(Agent, Delta);
    }

    RemoveFarGroups(Context);
    SpawnIn -= Delta;
    if (SpawnIn <= 0.0f)
    {
        SpawnIn = Settings.SpawnInterval;
        TrySpawn(Context, false);
    }
}

void FTNWKWildlifeSimulation::Refill(const FTNWKWildlifeContext& Context)
{
    Clear();
    for (int32 Attempt = 0; Attempt < Settings.MaxGroups * 4; ++Attempt)
    {
        TrySpawn(Context, true);
    }
    SpawnIn = Settings.SpawnInterval;
    TierIn = 0.0f;
}

void FTNWKWildlifeSimulation::MeasureGroups(const FTNWKWildlifeContext& Context)
{
    int32 Living[GroupCapacity] = {};
    for (FTNWKWildlifeGroup& Group : Groups)
    {
        if (Group.bActive)
        {
            Group.NearestToPlayer = UE_DOUBLE_BIG_NUMBER;
            Group.Centroid = FVector::ZeroVector;
        }
    }
    for (FTNWKWildlifeAgent& Agent : Agents)
    {
        const double Distance = FVector::Dist2D(Agent.Position, Context.PlayerLocation);
        Agent.DistanceToPlayer = static_cast<float>(Distance);
        FTNWKWildlifeGroup& Group = Groups[Agent.Group];
        Group.NearestToPlayer = FMath::Min(Group.NearestToPlayer, Distance);
        if (WildIsAlive(Agent.State))
        {
            Group.Centroid += Agent.Position;
            ++Living[Agent.Group];
        }
    }
    for (int32 Index = 0; Index < Groups.Num(); ++Index)
    {
        FTNWKWildlifeGroup& Group = Groups[Index];
        if (!Group.bActive)
        {
            continue;
        }
        if (Living[Index] > 0)
        {
            Group.Centroid /= static_cast<double>(Living[Index]);
        }
        else
        {
            Group.Centroid = Group.Home;
            Group.State = ETNWKWildlifeState::Dead;
        }
    }
}

void FTNWKWildlifeSimulation::AssignTiers(const FTNWKWildlifeContext& Context)
{
    TArray<int32, TInlineAllocator<32>> Nearest;
    const int32 Limit = Settings.MaxNearAgents;
    for (int32 Index = 0; Index < Agents.Num(); ++Index)
    {
        FTNWKWildlifeAgent& Agent = Agents[Index];
        const bool bQuiet = Context.bCombat && FVector::DistSquared2D(Agent.Position, Context.CombatLocation) < FMath::Square(CombatQuietRadius);
        Agent.Tier = bQuiet || Agent.DistanceToPlayer > WildMidRadius ? ETNWKWildlifeTier::Far : ETNWKWildlifeTier::Mid;
        if (bQuiet || Agent.DistanceToPlayer > WildNearRadius || Limit == 0)
        {
            continue;
        }
        int32 Place = Nearest.Num();
        while (Place > 0 && Agents[Nearest[Place - 1]].DistanceToPlayer > Agent.DistanceToPlayer)
        {
            --Place;
        }
        if (Place < Limit)
        {
            if (Nearest.Num() == Limit)
            {
                Nearest.Pop(EAllowShrinking::No);
            }
            Nearest.Insert(Index, Place);
        }
    }
    for (const int32 Index : Nearest)
    {
        Agents[Index].Tier = ETNWKWildlifeTier::Near;
    }
}

void FTNWKWildlifeSimulation::HearNoises()
{
    for (const FNoise& Noise : Noises)
    {
        const double Radius = WildNoiseRadius(Noise.Kind);
        for (int32 GroupIndex = 0; GroupIndex < Groups.Num(); ++GroupIndex)
        {
            if (!Groups[GroupIndex].bActive || !WildIsAlive(Groups[GroupIndex].State))
            {
                continue;
            }
            // One animal hearing it is enough: the rest go with it.
            double Closest = UE_DOUBLE_BIG_NUMBER;
            for (const FTNWKWildlifeAgent& Agent : Agents)
            {
                if (Agent.Group == GroupIndex)
                {
                    Closest = FMath::Min(Closest, FVector::DistSquared(Agent.Position, Noise.Location));
                }
            }
            if (Closest > FMath::Square(Radius))
            {
                continue;
            }
            if (Noise.Kind == ETNWKWildlifeNoise::Gunshot || Closest < FMath::Square(Radius * 0.6))
            {
                Frighten(GroupIndex, Noise.Location);
            }
            else if (Groups[GroupIndex].State == ETNWKWildlifeState::Feeding || Groups[GroupIndex].State == ETNWKWildlifeState::Travelling)
            {
                Groups[GroupIndex].Threat = FVector(Noise.Location.X, Noise.Location.Y, 0.0);
                SetGroupState(GroupIndex, ETNWKWildlifeState::Alert, 4.0f, 0.5f);
            }
        }
    }
    Noises.Reset();
}

// ---- What a group decides ------------------------------------------------------------------------

void FTNWKWildlifeSimulation::Think(int32 GroupIndex, float Elapsed, const FTNWKWildlifeContext& Context)
{
    FTNWKWildlifeGroup& Group = Groups[GroupIndex];
    const FTNWKWildlifeSpecies& Row = Species[Group.Species];
    if (!WildIsAlive(Group.State))
    {
        return;
    }

    // Its season or hour is over: it goes, and is gone once out of sight.
    if (!Group.bLeaving && TNWK::Wildlife::Presence(Row, Context.Season, Context.MinuteOfDay, Context.SnowCover, 1.0f) <= 0.0f)
    {
        Group.bLeaving = true;
        if (Row.IsBird())
        {
            TakeOff(GroupIndex, Context.PlayerLocation);
        }
    }

    const double PlayerSpeed = Context.PlayerVelocity.Size2D();
    double Notice = PlayerSpeed < 30.0 ? 0.55 : PlayerSpeed < 220.0 ? 1.0 : FMath::GetMappedRangeValueClamped(FVector2D(220.0, 1200.0), FVector2D(1.1, 1.9), PlayerSpeed);
    if (Context.bPlayerMounted && PlayerSpeed < 450.0)
    {
        Notice *= 0.75; // A horse at a walk is one more grazing animal.
    }
    if (Context.bPlayerCrouched)
    {
        Notice *= 0.6;
    }
    if (TNWK::Wildlife::DayPartFor(Context.Season, Context.MinuteOfDay) == ETNWKWildlifeDayPart::Night)
    {
        Notice *= 0.8;
    }
    Notice *= Group.Nerve;
    const double AlertAt = Row.AlertRadius * Notice;
    const double FleeAt = Row.FleeRadius * Notice;

    // A predator by a horse: the horse shies, the predator goes (HRS-05). It never comes closer.
    if (Row.bPredator && Context.bHorse && FVector::DistSquared2D(Group.Centroid, Context.HorseLocation) < FMath::Square(HorseFearRadius))
    {
        if (Group.FearIn <= 0.0f)
        {
            Group.FearIn = 8.0f;
            AddEvent(ETNWKWildlifeEventKind::PredatorNearHorse, Group, Group.Centroid);
        }
        Group.bLeaving = true;
        if (Group.State != ETNWKWildlifeState::Fleeing)
        {
            Frighten(GroupIndex, Context.HorseLocation);
        }
    }

    if (Group.State == ETNWKWildlifeState::Flying || Group.State == ETNWKWildlifeState::Landing)
    {
        ThinkInFlight(GroupIndex, FleeAt, Context);
    }
    else
    {
        ThinkOnFoot(GroupIndex, Elapsed, AlertAt, FleeAt, PlayerSpeed, Context);
    }
}

bool FTNWKWildlifeSimulation::NoticePredators(int32 GroupIndex)
{
    FTNWKWildlifeGroup& Group = Groups[GroupIndex];
    const FTNWKWildlifeSpecies& Row = Species[Group.Species];
    if (Row.bPredator || Row.IsWater() || Row.Body == ETNWKWildlifeBody::Raptor)
    {
        return false;
    }
    for (const FTNWKWildlifeGroup& Other : Groups)
    {
        if (!Other.bActive || !Species[Other.Species].bPredator || !WildIsAlive(Other.State))
        {
            continue;
        }
        const double Distance = FVector::Dist2D(Group.Centroid, Other.Centroid);
        if (Distance < Row.FleeRadius * 0.7)
        {
            Frighten(GroupIndex, Other.Centroid);
            return true;
        }
        if (Distance < Row.AlertRadius * 0.6 && Group.State != ETNWKWildlifeState::Alert)
        {
            Group.Threat = FVector(Other.Centroid.X, Other.Centroid.Y, 0.0);
            SetGroupState(GroupIndex, ETNWKWildlifeState::Alert, 5.0f, 0.8f);
            return true;
        }
    }
    return false;
}

void FTNWKWildlifeSimulation::ThinkOnFoot(int32 GroupIndex, float Elapsed, double AlertAt, double FleeAt, double PlayerSpeed, const FTNWKWildlifeContext& Context)
{
    FTNWKWildlifeGroup& Group = Groups[GroupIndex];
    const FTNWKWildlifeSpecies& Row = Species[Group.Species];
    const double Distance = Group.NearestToPlayer;

    if (Group.State == ETNWKWildlifeState::Fleeing)
    {
        if (Distance < AlertAt && Group.RetargetIn <= 0.0f && Row.IsGround())
        {
            // Still followed: bear away again, not in a dead straight line.
            Group.FleeYaw = ChooseFleeYaw(Group.Centroid, Context.PlayerLocation, 6000.0);
            Group.RetargetIn = 1.6f;
        }
        if (Group.FleeLeft <= 0.0)
        {
            if (Distance < FleeAt * 1.2)
            {
                Group.FleeLeft = Row.FleeDistance * 0.35;
            }
            else
            {
                // They stop, turn and look back.
                Group.Home = Group.Centroid;
                Group.Threat = FVector(Context.PlayerLocation.X, Context.PlayerLocation.Y, 0.0);
                SetGroupState(GroupIndex, ETNWKWildlifeState::Alert, Rand(3.0f, 6.0f), 0.9f);
            }
        }
        return;
    }

    if (Distance < FleeAt)
    {
        Frighten(GroupIndex, Context.PlayerLocation);
        return;
    }
    if (NoticePredators(GroupIndex))
    {
        return;
    }

    if (Distance > AlertAt * 2.0)
    {
        Group.Nerve = FMath::Min(1.0f, Group.Nerve + 0.02f * Elapsed);
    }

    switch (Group.State)
    {
    case ETNWKWildlifeState::Alert:
        if (Distance > AlertAt * 1.1)
        {
            if (Group.StateTime > Group.StateFor)
            {
                Group.Home = Group.Centroid;
                SetGroupState(GroupIndex, ETNWKWildlifeState::Feeding, Rand(20.0f, 50.0f), 2.5f);
            }
        }
        else if (PlayerSpeed < 60.0)
        {
            // Sit still and they go back to grazing, a little bolder each time.
            Group.QuietFor += Elapsed;
            if (Group.QuietFor > 6.0f)
            {
                Group.QuietFor = 0.0f;
                Group.Nerve = FMath::Max(0.4f, Group.Nerve - 0.2f);
                Group.Home = Group.Centroid;
                SetGroupState(GroupIndex, ETNWKWildlifeState::Feeding, Rand(20.0f, 50.0f), 3.0f);
            }
        }
        else if (Group.StateTime > 5.0f && Row.IsGround())
        {
            Group.Threat = FVector(Context.PlayerLocation.X, Context.PlayerLocation.Y, 0.0);
            FVector Patch;
            if (ChoosePatch(Group.Centroid, 2500.0, 5000.0, Context.PlayerLocation, Patch))
            {
                Group.Home = Patch;
                SetGroupState(GroupIndex, ETNWKWildlifeState::Withdrawing, 18.0f, 1.5f);
            }
        }
        return;

    case ETNWKWildlifeState::Feeding:
    case ETNWKWildlifeState::Travelling:
    case ETNWKWildlifeState::Drinking:
    case ETNWKWildlifeState::Stalking:
        if (Distance < AlertAt)
        {
            Group.QuietFor = 0.0f;
            Group.Threat = FVector(Context.PlayerLocation.X, Context.PlayerLocation.Y, 0.0);
            SetGroupState(GroupIndex, ETNWKWildlifeState::Alert, Rand(3.0f, 6.0f), 1.0f);
            return;
        }
        break;

    default:
        break;
    }

    if (Group.State == ETNWKWildlifeState::Stalking)
    {
        const bool bPreyThere = Groups.IsValidIndex(Group.Prey) && Groups[Group.Prey].bActive && Groups[Group.Prey].Serial == Group.PreySerial;
        const bool bPreyRan = !bPreyThere || Groups[Group.Prey].State == ETNWKWildlifeState::Fleeing || Groups[Group.Prey].State == ETNWKWildlifeState::Flying;
        if (bPreyRan || Group.StateTime > Group.StateFor)
        {
            // It watches them go. Nothing is caught on screen.
            Group.Home = Group.Centroid;
            SetGroupState(GroupIndex, ETNWKWildlifeState::Feeding, Rand(6.0f, 12.0f), 1.0f);
            return;
        }
        Group.Home = Groups[Group.Prey].Centroid;
        return;
    }

    const bool bArrived = Group.State != ETNWKWildlifeState::Feeding && FVector::DistSquared2D(Group.Centroid, Group.Home) < FMath::Square(400.0 + Row.Spread * 0.35);
    if (Group.State == ETNWKWildlifeState::Travelling || Group.State == ETNWKWildlifeState::Withdrawing)
    {
        if (bArrived || Group.StateTime > Group.StateFor)
        {
            Group.Home = Group.Centroid;
            SetGroupState(GroupIndex, ETNWKWildlifeState::Feeding, Rand(25.0f, 70.0f), 2.0f);
        }
        return;
    }
    if (Group.StateTime > Group.StateFor)
    {
        ChooseNext(GroupIndex, Context);
    }
}

void FTNWKWildlifeSimulation::ChooseNext(int32 GroupIndex, const FTNWKWildlifeContext& Context)
{
    FTNWKWildlifeGroup& Group = Groups[GroupIndex];
    const FTNWKWildlifeSpecies& Row = Species[Group.Species];
    if (Row.IsWater())
    {
        SetGroupState(GroupIndex, ETNWKWildlifeState::Feeding, Rand(25.0f, 70.0f), 0.0f);
        return;
    }

    if (Row.IsBird())
    {
        // Up of their own accord, and off to another patch.
        TakeOff(GroupIndex, Group.Centroid + WildDirection(Rand(-180.0f, 180.0f)) * 1000.0);
        return;
    }

    if (Row.bPredator && !Group.bLeaving)
    {
        for (int32 Index = 0; Index < Groups.Num(); ++Index)
        {
            const FTNWKWildlifeGroup& Other = Groups[Index];
            if (Other.bActive && !Species[Other.Species].bPredator && Species[Other.Species].IsGround() && WildIsAlive(Other.State)
                && FVector::DistSquared2D(Group.Centroid, Other.Centroid) < FMath::Square(14000.0))
            {
                Group.Prey = Index;
                Group.PreySerial = Other.Serial;
                Group.Home = Other.Centroid;
                SetGroupState(GroupIndex, ETNWKWildlifeState::Stalking, 45.0f, 1.0f);
                return;
            }
        }
    }

    // Down to the water, if there is any near and it has not just been.
    if (Group.State != ETNWKWildlifeState::Drinking && Random.FRand() < 0.35f)
    {
        for (const FTNWKWildlifeArea& Area : Areas)
        {
            const double Edge = FVector::Dist2D(Group.Centroid, Area.Centre) - Area.Radius;
            if (Area.IsWater() && Edge > 0.0 && Edge < 18000.0)
            {
                const FVector Out = (Group.Centroid - Area.Centre).GetSafeNormal2D();
                const FVector Shore = Area.Centre + Out * (Area.Radius + 60.0);
                if (!IsExcluded(Shore, 0.0, 500.0))
                {
                    Group.Home = FVector(Shore.X, Shore.Y, Group.Centroid.Z);
                    SetGroupState(GroupIndex, ETNWKWildlifeState::Drinking, static_cast<float>(Edge / Row.WalkSpeed) + Rand(18.0f, 32.0f), 2.0f);
                    return;
                }
            }
        }
    }

    FVector Patch;
    const bool bFar = Row.bPredator || Group.bLeaving;
    if (ChoosePatch(Group.Centroid, bFar ? 8000.0 : 2200.0, bFar ? 15000.0 : 7000.0, Context.PlayerLocation, Patch))
    {
        Group.Home = Patch;
        SetGroupState(GroupIndex, ETNWKWildlifeState::Travelling, bFar ? 120.0f : 75.0f, 2.5f);
    }
    else
    {
        SetGroupState(GroupIndex, ETNWKWildlifeState::Feeding, Rand(10.0f, 25.0f), 0.0f);
    }
}

void FTNWKWildlifeSimulation::ThinkInFlight(int32 GroupIndex, double FleeAt, const FTNWKWildlifeContext& Context)
{
    FTNWKWildlifeGroup& Group = Groups[GroupIndex];
    const FTNWKWildlifeSpecies& Row = Species[Group.Species];

    FVector Found;
    if (Ground != nullptr && ProbesLeft > 0 && Group.RetargetIn <= 0.0f)
    {
        --ProbesLeft;
        Group.RetargetIn = 1.0f;
        if (Ground->FindGround(FVector(Group.FlightCentre.X, Group.FlightCentre.Y, Group.FlightGround), 6000.0, 12000.0, Found))
        {
            Group.FlightGround = Found.Z;
        }
    }

    if (Row.Body == ETNWKWildlifeBody::Raptor)
    {
        if (Group.StateTime > Group.StateFor)
        {
            // Back to circling, or a slow slide along to the next rise of air.
            const bool bCircle = Group.FlightCurl == 0.0f && !Group.bLeaving;
            const float Radius = Rand(2600.0f, 4800.0f);
            Group.FlightCurl = bCircle ? FMath::RadiansToDegrees(Row.WalkSpeed / Radius) * (Random.FRand() < 0.5f ? -1.0f : 1.0f) : 0.0f;
            Group.FlightSpeed = Row.WalkSpeed;
            Group.StateTime = 0.0f;
            Group.StateFor = bCircle ? Rand(30.0f, 70.0f) : Rand(5.0f, 10.0f);
        }
        return;
    }

    if (Group.State == ETNWKWildlifeState::Landing)
    {
        if (FVector::DistSquared2D(Group.Home, Context.PlayerLocation) < FMath::Square(FleeAt * 1.1) || IsExcluded(Group.Home))
        {
            TakeOff(GroupIndex, Context.PlayerLocation); // Someone has walked under them, or the place is taken.
        }
        else if (FVector::DistSquared2D(Group.FlightCentre, Group.Home) < FMath::Square(300.0) || Group.StateTime > 25.0f)
        {
            if (Row.Body == ETNWKWildlifeBody::Waterfowl)
            {
                AddEvent(ETNWKWildlifeEventKind::SplashDown, Group, Group.Home);
            }
            SetGroupState(GroupIndex, ETNWKWildlifeState::Feeding, Rand(25.0f, 70.0f), 0.0f);
        }
        return;
    }

    if (Group.StateTime < Group.StateFor || Group.bLeaving)
    {
        return;
    }
    if (ChooseLanding(Group, Row, FleeAt, Context))
    {
        SetGroupState(GroupIndex, ETNWKWildlifeState::Landing, 25.0f, 0.4f);
    }
    else if (Group.StateTime > 40.0f)
    {
        Group.bLeaving = true;
        Group.FlightCurl = 0.0f;
    }
    else
    {
        Group.StateFor = Group.StateTime + 1.0f;
    }
}

bool FTNWKWildlifeSimulation::ChooseLanding(FTNWKWildlifeGroup& Group, const FTNWKWildlifeSpecies& Row, double FleeAt, const FTNWKWildlifeContext& Context)
{
    const double Clear = FMath::Max(FleeAt * 1.6, 5000.0);
    if (Row.Body == ETNWKWildlifeBody::Waterfowl)
    {
        for (int32 Index = 0; Index < Areas.Num(); ++Index)
        {
            const FTNWKWildlifeArea& Area = Areas[Index];
            if (Area.IsWater() && FVector::DistSquared2D(Area.Centre, Group.FlightCentre) < FMath::Square(60000.0)
                && FVector::DistSquared2D(Area.Centre, Context.PlayerLocation) > FMath::Square(Clear) && !IsExcluded(Area.Centre, 0.0, Row.Spread))
            {
                Group.Area = Index;
                Group.Home = Area.Centre;
                return true;
            }
        }
        return false;
    }
    if (Ground == nullptr)
    {
        return false;
    }
    for (int32 Try = 0; Try < 2; ++Try)
    {
        const FVector Point = Group.FlightCentre + WildDirection(Group.FlightYaw + Rand(-70.0f, 70.0f)) * Rand(3000.0f, 7500.0f);
        FVector Found;
        if (FVector::DistSquared2D(Point, Context.PlayerLocation) > FMath::Square(Clear) && !IsExcluded(Point, 0.0, Row.Spread + 300.0) && LivesAt(Row, Point)
            && Ground->FindGround(FVector(Point.X, Point.Y, Group.FlightGround), 6000.0, 12000.0, Found))
        {
            Group.Home = Found;
            return true;
        }
    }
    return false;
}

void FTNWKWildlifeSimulation::MoveFlock(FTNWKWildlifeGroup& Group, float DeltaSeconds)
{
    const FTNWKWildlifeSpecies& Row = Species[Group.Species];
    if (Group.State == ETNWKWildlifeState::Landing)
    {
        const double Distance = FVector::Dist2D(Group.FlightCentre, Group.Home);
        Group.FlightYaw = WildTurn(Group.FlightYaw, WildYawTo(Group.FlightCentre, Group.Home), 140.0f * DeltaSeconds);
        Group.FlightSpeed = static_cast<float>(FMath::Clamp(Distance * 0.9, 250.0, static_cast<double>(Row.RunSpeed) * 0.85));
        Group.FlightHeight = FMath::Min(Group.FlightHeight, 80.0 + Distance * 0.4);
        const FVector Ahead = Distance > 1500.0 ? WildDirection(Group.FlightYaw) : (Group.Home - Group.FlightCentre).GetSafeNormal2D();
        Group.FlightCentre += Ahead * FMath::Min(static_cast<double>(Group.FlightSpeed * DeltaSeconds), Distance);
        Group.FlightGround = FMath::FInterpTo(Group.FlightGround, Group.Home.Z, static_cast<double>(DeltaSeconds), 1.0);
    }
    else
    {
        const FVector Ahead = Group.FlightCentre + WildDirection(Group.FlightYaw) * 2500.0;
        if (IsExcluded(Ahead, Group.FlightHeight, Row.Spread))
        {
            Group.FlightYaw += (Group.FlightCurl < 0.0f ? -100.0f : 100.0f) * DeltaSeconds;
        }
        else
        {
            Group.FlightYaw += Group.FlightCurl * DeltaSeconds;
        }
        Group.FlightYaw = FRotator::NormalizeAxis(Group.FlightYaw);
        Group.FlightHeight = FMath::FInterpTo(Group.FlightHeight, Group.FlightTarget, static_cast<double>(DeltaSeconds), 0.45);
        const FVector Next = Group.FlightCentre + WildDirection(Group.FlightYaw) * (Group.FlightSpeed * DeltaSeconds);
        Group.FlightCentre = Constrain(Group.FlightCentre, Next, Group.FlightHeight, false);
    }
    Group.FlightCentre.Z = Group.FlightGround + Group.FlightHeight;
}

// ---- Changing state ------------------------------------------------------------------------------

void FTNWKWildlifeSimulation::SetGroupState(int32 GroupIndex, ETNWKWildlifeState State, float For, float MaxDelay)
{
    FTNWKWildlifeGroup& Group = Groups[GroupIndex];
    Group.State = State;
    Group.StateTime = 0.0f;
    Group.StateFor = For;
    for (FTNWKWildlifeAgent& Agent : Agents)
    {
        if (Agent.Group == GroupIndex)
        {
            Agent.Delay = Rand(0.0f, MaxDelay);
        }
    }
}

void FTNWKWildlifeSimulation::Frighten(int32 GroupIndex, const FVector& Threat)
{
    FTNWKWildlifeGroup& Group = Groups[GroupIndex];
    const FTNWKWildlifeSpecies& Row = Species[Group.Species];
    if (Row.IsBird())
    {
        TakeOff(GroupIndex, Threat);
        return;
    }
    const bool bRunning = Group.State == ETNWKWildlifeState::Fleeing;
    Group.Threat = FVector(Threat.X, Threat.Y, 0.0);
    Group.Nerve = FMath::Min(1.2f, Group.Nerve + 0.35f);
    Group.QuietFor = 0.0f;
    Group.FleeLeft = Row.FleeDistance * Rand(0.8f, 1.15f);
    Group.FleeYaw = Row.Body == ETNWKWildlifeBody::Fish ? WildYawTo(Threat, Group.Centroid) : ChooseFleeYaw(Group.Centroid, Threat, Row.FleeDistance);
    Group.RetargetIn = 1.6f;
    if (!bRunning)
    {
        SetGroupState(GroupIndex, ETNWKWildlifeState::Fleeing, 30.0f, 0.35f);
        if (Row.IsGround())
        {
            AddEvent(ETNWKWildlifeEventKind::Ran, Group, Group.Centroid);
        }
    }
}

void FTNWKWildlifeSimulation::TakeOff(int32 GroupIndex, const FVector& Threat)
{
    FTNWKWildlifeGroup& Group = Groups[GroupIndex];
    const FTNWKWildlifeSpecies& Row = Species[Group.Species];
    const bool bWasFlying = Group.State == ETNWKWildlifeState::Flying;
    const bool bOnGround = !bWasFlying && Group.State != ETNWKWildlifeState::Landing;

    Group.Threat = FVector(Threat.X, Threat.Y, 0.0);
    Group.FlightYaw = ChooseFleeYaw(Group.Centroid, Threat, Row.FleeDistance);
    Group.FlightSpeed = Row.RunSpeed * 0.85f;
    if (Row.Body == ETNWKWildlifeBody::Raptor)
    {
        Group.FlightCurl = 0.0f;
        Group.FlightTarget = Row.CruiseHeight * Rand(1.0f, 1.3f);
        Group.StateTime = 0.0f;
        Group.StateFor = Rand(10.0f, 16.0f);
        return;
    }
    Group.FlightCurl = Rand(5.0f, 16.0f) * (Random.FRand() < 0.5f ? -1.0f : 1.0f);
    Group.FlightTarget = Row.CruiseHeight * Rand(0.75f, 1.25f);
    if (bOnGround)
    {
        Group.FlightCentre = Group.Centroid;
        Group.FlightGround = Group.Centroid.Z;
        Group.FlightHeight = 150.0;
        AddEvent(ETNWKWildlifeEventKind::TookOff, Group, Group.Centroid);
    }
    // One bird goes and the rest are up within a third of a second.
    SetGroupState(GroupIndex, ETNWKWildlifeState::Flying, Rand(7.0f, 13.0f), bWasFlying ? 0.0f : 0.32f);
}

float FTNWKWildlifeSimulation::ChooseFleeYaw(const FVector& From, const FVector& Threat, double Distance)
{
    const float Away = FVector::DistSquared2D(From, Threat) > 1.0 ? WildYawTo(Threat, From) : Rand(-180.0f, 180.0f);
    static constexpr float Turns[] = { 0.0f, 25.0f, -25.0f, 50.0f, -50.0f, 80.0f, -80.0f, 115.0f, -115.0f };
    float Best = Away;
    double BestScore = -UE_DOUBLE_BIG_NUMBER;
    for (const float Turn : Turns)
    {
        const FVector Heading = WildDirection(Away + Turn);
        double Score = FMath::Cos(FMath::DegreesToRadians(static_cast<double>(Turn))) + Rand(0.0f, 0.12f);
        for (const double Along : { 1500.0, 5000.0, Distance * 0.6, Distance })
        {
            const FVector Point = From + Heading * Along;
            if (IsExcluded(Point, 0.0, 800.0))
            {
                Score -= 1.5;
            }
            for (const FTNWKWildlifeArea& Area : Areas)
            {
                if (Area.Kind == ETNWKWildlifeHabitat::Pool && Area.Contains2D(Point))
                {
                    Score -= 0.6;
                }
            }
        }
        if (Score > BestScore)
        {
            BestScore = Score;
            Best = Away + Turn;
        }
    }
    return FRotator::NormalizeAxis(Best);
}

bool FTNWKWildlifeSimulation::ChoosePatch(const FVector& From, double MinDistance, double MaxDistance, const FVector& AwayFrom, FVector& OutPatch)
{
    for (int32 Try = 0; Try < 6; ++Try)
    {
        const FVector Point = From + WildDirection(Rand(-180.0f, 180.0f)) * FMath::Lerp(MinDistance, MaxDistance, static_cast<double>(Random.FRand()));
        // Never towards the player, and never into water or a place that is not theirs.
        if (FVector::DistSquared2D(Point, AwayFrom) < FVector::DistSquared2D(From, AwayFrom) || IsExcluded(Point, 0.0, 1200.0))
        {
            continue;
        }
        if (Areas.ContainsByPredicate([&Point](const FTNWKWildlifeArea& Area) { return Area.IsWater() && Area.Contains2D(Point, 300.0); }))
        {
            continue;
        }
        OutPatch = Point;
        return true;
    }
    return false;
}

void FTNWKWildlifeSimulation::AddEvent(ETNWKWildlifeEventKind Kind, const FTNWKWildlifeGroup& Group, const FVector& Location)
{
    if (Events.Num() < GroupCapacity)
    {
        FTNWKWildlifeEvent& Event = Events.AddDefaulted_GetRef();
        Event.Kind = Kind;
        Event.SpeciesId = Species[Group.Species].SpeciesId;
        Event.Location = Location;
        Event.Count = Group.Count;
    }
}

// ---- One animal ----------------------------------------------------------------------------------

void FTNWKWildlifeSimulation::UpdateAgent(FTNWKWildlifeAgent& Agent, float DeltaSeconds)
{
    const FTNWKWildlifeGroup& Group = Groups[Agent.Group];
    const FTNWKWildlifeSpecies& Row = Species[Agent.Species];
    if (Agent.State == ETNWKWildlifeState::Dying && Agent.StateTime == 0.0f)
    {
        AddEvent(ETNWKWildlifeEventKind::Downed, Group, Agent.Position);
    }
    Agent.StateTime += DeltaSeconds;
    Agent.ActIn -= DeltaSeconds;

    if (!WildIsAlive(Agent.State))
    {
        if (Agent.State == ETNWKWildlifeState::Dying)
        {
            Agent.Speed = FMath::FInterpTo(Agent.Speed, 0.0f, DeltaSeconds, 5.0f);
            Agent.VerticalSpeed = Agent.bAirborne ? Agent.VerticalSpeed - 980.0f * DeltaSeconds : 0.0f;
            Agent.Position += WildDirection(Agent.Yaw) * (Agent.Speed * DeltaSeconds) + FVector(0.0, 0.0, Agent.VerticalSpeed * DeltaSeconds);
            if (Agent.Position.Z <= Agent.GroundZ)
            {
                Agent.Position.Z = Agent.GroundZ;
                Agent.bAirborne = false;
            }
            if (Agent.StateTime > 1.4f && !Agent.bAirborne)
            {
                Agent.State = ETNWKWildlifeState::Dead;
                Agent.StateTime = 0.0f;
                Agent.Speed = 0.0f;
            }
        }
        return;
    }

    if (Agent.State != Group.State && WildIsAlive(Group.State))
    {
        Agent.Delay -= DeltaSeconds;
        if (Agent.Delay <= 0.0f)
        {
            Agent.State = Group.State;
            Agent.StateTime = 0.0f;
            Agent.ActIn = 0.0f;
            if (Agent.State == ETNWKWildlifeState::Flying && !Agent.bAirborne)
            {
                Agent.bAirborne = true;
                Agent.Yaw = Group.FlightYaw + Rand(-25.0f, 25.0f);
                Agent.Speed = 280.0f;
                Agent.VerticalSpeed = 420.0f;
            }
        }
    }

    if (Agent.bAirborne)
    {
        MoveInAir(Agent, Group, Row, DeltaSeconds);
    }
    else if (Row.IsWater())
    {
        MoveInWater(Agent, Group, Row, DeltaSeconds);
    }
    else
    {
        MoveOnGround(Agent, Group, Row, DeltaSeconds);
    }
    Agent.Phase = FMath::Frac(Agent.Phase);
}

void FTNWKWildlifeSimulation::MoveOnGround(FTNWKWildlifeAgent& Agent, const FTNWKWildlifeGroup& Group, const FTNWKWildlifeSpecies& Row, float DeltaSeconds)
{
    // Each keeps its own pace, a little apart from its neighbour's.
    const float Own = 0.93f + 0.13f * FMath::Frac(Agent.Id * 0.618f);
    float WantYaw = Agent.Yaw;
    float WantHead = 0.0f;
    bool bGoing = true;

    switch (Agent.State)
    {
    case ETNWKWildlifeState::Fleeing:
    {
        const float Fan = FMath::Clamp(static_cast<float>(FVector::CrossProduct(WildDirection(Group.FleeYaw), Agent.Position - Group.Centroid).Z) * 0.012f, -14.0f, 14.0f);
        WantYaw = Group.FleeYaw + Fan;
        if (Row.Body == ETNWKWildlifeBody::Rabbit)
        {
            WantYaw += 42.0f * FMath::Sin(Agent.StateTime * 5.5f + Agent.Id);
        }
        Agent.WantSpeed = Row.RunSpeed * Own * (0.7f + 0.3f * Agent.Scale);
        break;
    }

    case ETNWKWildlifeState::Travelling:
    case ETNWKWildlifeState::Withdrawing:
    case ETNWKWildlifeState::Drinking:
    case ETNWKWildlifeState::Stalking:
    {
        const double Close = Agent.State == ETNWKWildlifeState::Drinking ? 0.35 : 1.0;
        Agent.Goal = Group.Home + Agent.Offset * Close;
        const double Distance = FVector::Dist2D(Agent.Position, Agent.Goal);
        const float Pace = Agent.State == ETNWKWildlifeState::Stalking ? 0.7f : Agent.State == ETNWKWildlifeState::Withdrawing ? 1.5f : 1.0f;
        Agent.WantSpeed = Distance < 90.0 ? 0.0f : Row.WalkSpeed * Own * Pace * (Distance > 6000.0 ? 1.7f : 1.0f);
        WantYaw = WildYawTo(Agent.Position, Agent.Goal);
        bGoing = Agent.WantSpeed > 0.0f;
        WantHead = !bGoing && Agent.State == ETNWKWildlifeState::Drinking ? 1.0f : Agent.State == ETNWKWildlifeState::Stalking ? 0.35f : 0.0f;
        break;
    }

    case ETNWKWildlifeState::Alert:
        Agent.WantSpeed = 0.0f;
        bGoing = false;
        if (Row.Body != ETNWKWildlifeBody::Rabbit) // A rabbit freezes as it is.
        {
            WantYaw = WildYawTo(Agent.Position, Group.Threat) + 35.0f * FMath::Sin(Agent.Id * 2.4f);
        }
        break;

    default: // Feeding: a few steps, a long while with the head down, now and then a look round.
        if (Agent.ActIn <= 0.0f)
        {
            const float Roll = Random.FRand();
            Agent.Goal = Roll < 0.55f ? Group.Home + Agent.Offset + WildDirection(Rand(-180.0f, 180.0f)) * Rand(80.0f, 380.0f) : Agent.Position;
            Agent.bLooking = Roll > 0.85f;
            Agent.ActIn = Roll > 0.85f ? Rand(1.5f, 3.5f) : Rand(4.0f, 13.0f);
        }
        {
            const double Distance = FVector::Dist2D(Agent.Position, Agent.Goal);
            Agent.WantSpeed = Distance < 45.0 ? 0.0f : Row.WalkSpeed * 0.65f * Own * (Distance > 2500.0 ? 2.0f : 1.0f);
            bGoing = Agent.WantSpeed > 0.0f;
            if (bGoing)
            {
                WantYaw = WildYawTo(Agent.Position, Agent.Goal);
            }
            WantHead = Agent.bLooking ? 0.0f : 1.0f;
        }
        break;
    }

    if (Agent.BlockedFor > 0.0f)
    {
        Agent.BlockedFor -= DeltaSeconds;
        WantYaw += Agent.BlockedTurn;
        if (Agent.BlockedFor <= 0.0f)
        {
            Agent.BlockedTurn = 0.0f;
        }
    }

    const float Quick = Agent.Speed / FMath::Max(Row.RunSpeed, 1.0f);
    Agent.Yaw = WildTurn(Agent.Yaw, WantYaw, FMath::Lerp(95.0f, 260.0f, Quick) * DeltaSeconds);
    const float Facing = FMath::Max(0.15f, FMath::Cos(FMath::DegreesToRadians(FMath::FindDeltaAngleDegrees(Agent.Yaw, WantYaw))));
    const float Want = Agent.WantSpeed * Facing;
    const float Rate = Agent.State == ETNWKWildlifeState::Fleeing ? 1900.0f : Want < Agent.Speed ? 900.0f : 220.0f;
    Agent.Speed = FMath::FInterpConstantTo(Agent.Speed, Want, DeltaSeconds, Rate);

    FVector Move = WildDirection(Agent.Yaw) * (Agent.Speed * DeltaSeconds);
    if (Agent.Tier == ETNWKWildlifeTier::Near && Agent.Speed > 1.0f)
    {
        Move += Separate(Agent, Row.Size * 1.3) * DeltaSeconds;
    }
    Agent.Position = Constrain(Agent.Position, Agent.Position + Move, 0.0, true);

    ProbeGround(Agent, DeltaSeconds);
    // GroundZ is the height where the next look-up falls due, so moving animals reach it just then.
    Agent.Position.Z = Agent.Speed < 5.0f || Agent.ProbeIn <= 0.0f
        ? FMath::FInterpTo(Agent.Position.Z, Agent.GroundZ, static_cast<double>(DeltaSeconds), 7.0)
        : FMath::Lerp(Agent.Position.Z, Agent.GroundZ, static_cast<double>(DeltaSeconds / (Agent.ProbeIn + DeltaSeconds)));
    Agent.HeadDown = FMath::FInterpTo(Agent.HeadDown, bGoing && Quick > 0.2f ? 0.0f : WantHead, DeltaSeconds, WantHead > Agent.HeadDown ? 2.0f : 7.0f);

    // One stride is about 1.6 body heights at a walk and three at a run.
    const float Stride = Row.Size * Agent.Scale * FMath::Lerp(1.6f, 3.2f, FMath::Clamp(Quick, 0.0f, 1.0f));
    Agent.Phase += Agent.Speed * DeltaSeconds / FMath::Max(Stride, 1.0f);
}

void FTNWKWildlifeSimulation::MoveInWater(FTNWKWildlifeAgent& Agent, const FTNWKWildlifeGroup& Group, const FTNWKWildlifeSpecies& Row, float DeltaSeconds)
{
    if (!Areas.IsValidIndex(Group.Area))
    {
        return;
    }
    const FTNWKWildlifeArea& Area = Areas[Group.Area];
    const bool bFish = Row.Body == ETNWKWildlifeBody::Fish;
    const double Surface = Area.Centre.Z - (bFish ? 45.0 + 12.0 * (Agent.Id % 4) : 0.0);
    if (Agent.ActIn <= 0.0f)
    {
        const FVector Near = Group.Home + Agent.Offset * 0.7 + WildDirection(Rand(-180.0f, 180.0f)) * Rand(100.0f, 500.0f);
        const FVector Out = Near - Area.Centre;
        const double Reach = FMath::Min(Out.Size2D(), Area.Radius * 0.85);
        Agent.Goal = Area.Centre + Out.GetSafeNormal2D() * Reach;
        Agent.ActIn = Rand(3.0f, 9.0f);
    }
    const bool bFleeing = Agent.State == ETNWKWildlifeState::Fleeing;
    if (bFleeing)
    {
        const FVector Out = Agent.Position + WildDirection(Group.FleeYaw + 30.0f * FMath::Sin(Agent.Id * 1.7f)) * 400.0 - Area.Centre;
        Agent.Goal = Area.Centre + Out.GetSafeNormal2D() * FMath::Min(Out.Size2D(), Area.Radius * 0.85);
    }
    const double Distance = FVector::Dist2D(Agent.Position, Agent.Goal);
    Agent.WantSpeed = Agent.State == ETNWKWildlifeState::Alert && !bFish ? 0.0f : Distance < 40.0 ? 0.0f : bFleeing ? Row.RunSpeed : Row.WalkSpeed;
    if (Distance > 40.0)
    {
        Agent.Yaw = WildTurn(Agent.Yaw, WildYawTo(Agent.Position, Agent.Goal), (bFleeing ? 400.0f : 80.0f) * DeltaSeconds);
    }
    Agent.Speed = FMath::FInterpTo(Agent.Speed, Agent.WantSpeed, DeltaSeconds, bFleeing ? 8.0f : 1.5f);

    FVector Next = Agent.Position + WildDirection(Agent.Yaw) * (Agent.Speed * DeltaSeconds);
    const FVector FromCentre = Next - Area.Centre;
    if (FromCentre.Size2D() > Area.Radius * 0.92)
    {
        const FVector Edge = Area.Centre + FromCentre.GetSafeNormal2D() * (Area.Radius * 0.92);
        Next.X = Edge.X;
        Next.Y = Edge.Y;
    }
    Agent.Position = Constrain(Agent.Position, Next, 0.0, false);
    Agent.GroundZ = Surface;
    Agent.Position.Z = FMath::FInterpTo(Agent.Position.Z, Surface, static_cast<double>(DeltaSeconds), 6.0);
    // Ducks tip up to feed; fish beat their tails.
    Agent.HeadDown = FMath::FInterpTo(Agent.HeadDown, !bFish && Agent.State == ETNWKWildlifeState::Feeding && (Agent.Id + FMath::FloorToInt32(Agent.StateTime * 0.12f)) % 3 == 0 ? 1.0f : 0.0f, DeltaSeconds, 2.0f);
    Agent.Phase += (0.5f + Agent.Speed * 0.012f) * DeltaSeconds;
}

void FTNWKWildlifeSimulation::MoveInAir(FTNWKWildlifeAgent& Agent, const FTNWKWildlifeGroup& Group, const FTNWKWildlifeSpecies& Row, float DeltaSeconds)
{
    const float OldYaw = Agent.Yaw;
    const bool bFlying = Group.State == ETNWKWildlifeState::Flying;
    const FVector Along = WildDirection(Group.FlightYaw);
    const FVector Across(-Along.Y, Along.X, 0.0);
    FVector Target;
    float Want = 0.0f;
    if (bFlying)
    {
        // A loose, breathing formation about the flock's centre.
        const double Breath = 1.0 + 0.25 * FMath::Sin(Agent.StateTime * 0.8 + Agent.Id * 1.3);
        Target = Group.FlightCentre + (Along * Agent.Offset.X + Across * Agent.Offset.Y) * (0.75 * Breath);
        Target.Z += Agent.Offset.Z + 45.0 * FMath::Sin(Agent.StateTime * 1.1 + Agent.Id);
        const FVector Lead = Along * Group.FlightSpeed + (Target - Agent.Position) * 0.9;
        Want = static_cast<float>(FMath::Clamp(Lead.Size2D(), Row.RunSpeed * 0.35, Row.RunSpeed * 1.35));
        Agent.Yaw = WildTurn(Agent.Yaw, static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Lead.Y, Lead.X))), 190.0f * DeltaSeconds);
    }
    else
    {
        Target = Group.Home + Agent.Offset * (Row.IsWater() ? 0.6 : 1.0);
        Target.Z = Group.Home.Z;
        const double Distance = FVector::Dist2D(Agent.Position, Target);
        Target.Z += FMath::Min(Distance * 0.42, FMath::Max(Group.FlightHeight, 300.0));
        Want = static_cast<float>(FMath::Clamp(Distance * 1.1, 160.0, static_cast<double>(Row.RunSpeed)));
        Agent.Yaw = WildTurn(Agent.Yaw, WildYawTo(Agent.Position, Target), 320.0f * DeltaSeconds);
    }

    Agent.Speed = FMath::FInterpTo(Agent.Speed, Want, DeltaSeconds, 2.2f);
    const float WantRise = static_cast<float>(FMath::Clamp((Target.Z - Agent.Position.Z) * 1.4, -520.0, 620.0));
    Agent.VerticalSpeed = FMath::FInterpTo(Agent.VerticalSpeed, WantRise, DeltaSeconds, 4.0f);

    FVector Next = Agent.Position;
    const double ToTarget = FVector::Dist2D(Agent.Position, Target);
    const bool bSettling = !bFlying && ToTarget < 500.0;
    const FVector Heading = bSettling ? (Target - Agent.Position).GetSafeNormal2D() : WildDirection(Agent.Yaw);
    Next += Heading * (bSettling ? FMath::Min(static_cast<double>(Agent.Speed * DeltaSeconds), ToTarget) : static_cast<double>(Agent.Speed * DeltaSeconds));
    Next.Z += Agent.VerticalSpeed * DeltaSeconds;
    Agent.GroundZ = bFlying ? Group.FlightGround : Group.Home.Z;
    Next.Z = FMath::Max(Next.Z, Agent.GroundZ);
    Agent.Position = Constrain(Agent.Position, Next, Next.Z - Agent.GroundZ, false);

    if (!bFlying && ToTarget < 60.0 && Agent.Position.Z - Agent.GroundZ < 45.0)
    {
        Agent.bAirborne = false;
        Agent.Speed = 0.0f;
        Agent.VerticalSpeed = 0.0f;
        Agent.ProbeIn = 0.0f;
        Agent.Goal = Agent.Position;
        Agent.ActIn = Rand(0.5f, 2.5f);
    }

    Agent.HeadDown = 0.0f;
    const float TurnRate = FMath::FindDeltaAngleDegrees(OldYaw, Agent.Yaw) / FMath::Max(DeltaSeconds, 0.001f);
    Agent.Bank = FMath::FInterpTo(Agent.Bank, FMath::Clamp(TurnRate * 0.4f, -40.0f, 40.0f), DeltaSeconds, 5.0f);
    // Hard beats climbing, slow ones level; a hawk mostly holds its wings still.
    const float Beats = Row.Body == ETNWKWildlifeBody::Raptor ? (Agent.VerticalSpeed > 60.0f ? 2.0f : 0.12f) : (Row.Body == ETNWKWildlifeBody::Waterfowl ? 6.0f : 3.6f) + FMath::Max(Agent.VerticalSpeed, 0.0f) * 0.006f;
    Agent.Phase += Beats * DeltaSeconds;
}

void FTNWKWildlifeSimulation::ProbeGround(FTNWKWildlifeAgent& Agent, float DeltaSeconds)
{
    Agent.ProbeIn -= DeltaSeconds;
    if (Agent.ProbeIn > 0.0f || ProbesLeft <= 0 || Ground == nullptr)
    {
        return;
    }
    --ProbesLeft;
    const float Every = Agent.Tier == ETNWKWildlifeTier::Near ? 0.22f : Agent.Tier == ETNWKWildlifeTier::Mid ? 0.5f : 1.2f;
    Agent.ProbeIn = Agent.Speed < 5.0f ? Every * 5.0f : Every;

    const double Ahead = Agent.Speed * Every;
    const FVector Point(Agent.Position.X + WildDirection(Agent.Yaw).X * Ahead, Agent.Position.Y + WildDirection(Agent.Yaw).Y * Ahead, Agent.GroundZ);
    FVector Found;
    if (Ground->FindGround(Point, 250.0 + Ahead, 400.0 + Ahead, Found) && FMath::Abs(Found.Z - Agent.GroundZ) <= 70.0 + Ahead * 0.9)
    {
        Agent.GroundZ = Found.Z;
        return;
    }
    if (Agent.Speed >= 5.0f)
    {
        // A wall, a drop or the edge of the ground: turn off it and look again at once.
        if (Agent.BlockedFor <= 0.0f)
        {
            Agent.BlockedTurn = Random.FRand() < 0.5f ? -105.0f : 105.0f;
        }
        Agent.BlockedFor = 0.9f;
        Agent.Speed = 0.0f;
        Agent.ProbeIn = 0.1f;
        Agent.Goal = Agent.Position;
    }
}

FVector FTNWKWildlifeSimulation::Separate(const FTNWKWildlifeAgent& Agent, double Distance) const
{
    FVector Push = FVector::ZeroVector;
    for (const FTNWKWildlifeAgent& Other : Agents)
    {
        if (Other.Group == Agent.Group && Other.Id != Agent.Id)
        {
            const FVector Apart(Agent.Position.X - Other.Position.X, Agent.Position.Y - Other.Position.Y, 0.0);
            const double Gap = Apart.Size();
            if (Gap < Distance && Gap > 1.0)
            {
                Push += Apart / Gap * (Distance - Gap);
            }
        }
    }
    return Push.GetClampedToMaxSize(120.0);
}

FVector FTNWKWildlifeSimulation::Constrain(const FVector& From, const FVector& To, double HeightAboveGround, bool bKeepsDry) const
{
    FVector Result = To;
    for (int32 Pass = 0; Pass < 2; ++Pass)
    {
        for (const FTNWKWildlifeExclusion& Exclusion : Exclusions)
        {
            if (HeightAboveGround < Exclusion.Height && FVector::DistSquared2D(Result, Exclusion.Centre) < FMath::Square(Exclusion.Radius))
            {
                const FVector Edge = Exclusion.Centre + (Result - Exclusion.Centre).GetSafeNormal2D() * (Exclusion.Radius + 1.0);
                Result.X = Edge.X;
                Result.Y = Edge.Y;
            }
        }
        if (bKeepsDry)
        {
            for (const FTNWKWildlifeArea& Area : Areas)
            {
                // Creeks are shallow enough to cross; pools are not.
                if (Area.Kind == ETNWKWildlifeHabitat::Pool && Area.Contains2D(Result) && !Area.Contains2D(From))
                {
                    const FVector Edge = Area.Centre + (Result - Area.Centre).GetSafeNormal2D() * (Area.Radius + 1.0);
                    Result.X = Edge.X;
                    Result.Y = Edge.Y;
                }
            }
        }
    }
    if (IsExcluded(Result, HeightAboveGround))
    {
        // Two overlapping exclusions: stay where it was, which was outside both. A bird goes up and over.
        Result = From;
        Result.Z = FMath::Max(From.Z, To.Z);
    }
    return Result;
}

// ---- Coming and going ----------------------------------------------------------------------------

bool FTNWKWildlifeSimulation::IsUnseen(const FTNWKWildlifeContext& Context, const FTNWKWildlifeSpecies& Row, const FVector& Point, double Spread) const
{
    const FVector ToPoint = Point - Context.ViewLocation;
    const double Distance = ToPoint.Size();
    if (Distance - Spread > Row.DrawDistance)
    {
        return true; // Too far to be drawn at all.
    }
    if (Distance <= Spread + 1.0)
    {
        return false;
    }
    const double Angle = FMath::Acos(FMath::Clamp(FVector::DotProduct(ToPoint / Distance, Context.ViewForward), -1.0, 1.0));
    const double Cone = FMath::Acos(FMath::Clamp(Context.ViewConeCos, -1.0, 1.0));
    return Angle > Cone + FMath::Asin(FMath::Min(Spread / Distance, 1.0));
}

void FTNWKWildlifeSimulation::RemoveFarGroups(const FTNWKWildlifeContext& Context)
{
    for (int32 Index = 0; Index < Groups.Num(); ++Index)
    {
        const FTNWKWildlifeGroup& Group = Groups[Index];
        if (!Group.bActive)
        {
            continue;
        }
        const FTNWKWildlifeSpecies& Row = Species[Group.Species];
        const bool bFar = Group.NearestToPlayer > WildForgetDistance(Row);
        if (!bFar && !Group.bLeaving)
        {
            continue;
        }
        // Leaving, or left behind: only once no member could be on screen.
        bool bGone = Group.NearestToPlayer > 6000.0;
        for (const FTNWKWildlifeAgent& Agent : Agents)
        {
            if (!bGone)
            {
                break;
            }
            if (Agent.Group == Index)
            {
                bGone = IsUnseen(Context, Row, Agent.Position, Row.Size * 2.0 + 150.0);
            }
        }
        if (bGone)
        {
            RemoveGroup(Index);
        }
    }
}

void FTNWKWildlifeSimulation::RemoveGroup(int32 GroupIndex)
{
    for (int32 Index = Agents.Num() - 1; Index >= 0; --Index)
    {
        if (Agents[Index].Group == GroupIndex)
        {
            Agents.RemoveAtSwap(Index, EAllowShrinking::No);
        }
    }
    Groups[GroupIndex] = FTNWKWildlifeGroup();
}

int32 FTNWKWildlifeSimulation::ChooseSpecies(const FTNWKWildlifeContext& Context)
{
    int32 Same[MaxSpecies] = {};
    int32 Predators = 0;
    int32 Birds = 0;
    int32 Herds = 0;
    for (const FTNWKWildlifeGroup& Group : Groups)
    {
        if (Group.bActive)
        {
            const FTNWKWildlifeSpecies& Row = Species[Group.Species];
            ++Same[Group.Species];
            Predators += Row.bPredator ? 1 : 0;
            Birds += Row.Body == ETNWKWildlifeBody::Songbird ? 1 : 0;
            Herds += Row.IsGround() && !Row.bPredator ? 1 : 0;
        }
    }

    // Room is kept for each kind, so a dusk full of rabbits still has birds in it.
    float Weights[MaxSpecies] = {};
    float Total = 0.0f;
    for (int32 Index = 0; Index < Species.Num(); ++Index)
    {
        const FTNWKWildlifeSpecies& Row = Species[Index];
        const bool bFull = (Row.bPredator && Predators >= 1)
            || (Row.Body == ETNWKWildlifeBody::Raptor && Same[Index] >= 1)
            || (Row.Body == ETNWKWildlifeBody::Songbird && Birds >= FMath::Max(2, Settings.MaxGroups * 2 / 5))
            || (Row.IsGround() && !Row.bPredator && Herds >= FMath::Max(2, Settings.MaxGroups / 2))
            || (Row.IsWater() && Same[Index] >= 2);
        if (!bFull)
        {
            Weights[Index] = TNWK::Wildlife::Presence(Row, Context.Season, Context.MinuteOfDay, Context.SnowCover, Context.WeatherActivity) / (1.0f + Same[Index]);
            Total += Weights[Index];
        }
    }
    if (Total <= 0.0f)
    {
        return INDEX_NONE;
    }
    float Pick = Random.FRand() * Total;
    int32 Last = INDEX_NONE;
    for (int32 Index = 0; Index < Species.Num(); ++Index)
    {
        if (Weights[Index] > 0.0f)
        {
            Last = Index;
            Pick -= Weights[Index];
            if (Pick <= 0.0f)
            {
                break;
            }
        }
    }
    return Last;
}

bool FTNWKWildlifeSimulation::LivesAt(const FTNWKWildlifeSpecies& Row, const FVector& Point) const
{
    int32 Here = 0;
    for (const FTNWKWildlifeArea& Area : Areas)
    {
        if (Area.Contains2D(Point))
        {
            Here |= static_cast<int32>(Area.Kind);
        }
        else if (Area.IsWater() && Area.Contains2D(Point, 2500.0))
        {
            Here |= static_cast<int32>(ETNWKWildlifeHabitat::Creek); // The banks.
        }
    }
    const int32 Water = static_cast<int32>(ETNWKWildlifeHabitat::Creek | ETNWKWildlifeHabitat::Pool);
    if ((Here & ~Water) == 0)
    {
        Here |= Settings.DefaultHabitats;
    }
    return (Here & Row.Habitats) != 0 && !Areas.ContainsByPredicate([&Point](const FTNWKWildlifeArea& Area) { return Area.IsWater() && Area.Contains2D(Point); });
}

bool FTNWKWildlifeSimulation::ChooseSpawnPoint(int32 SpeciesIndex, const FTNWKWildlifeContext& Context, bool bUnderCover, FVector& OutPoint, int32& OutArea)
{
    const FTNWKWildlifeSpecies& Row = Species[SpeciesIndex];
    OutArea = INDEX_NONE;
    const double Clear = Row.FleeRadius * 1.4 + Row.Spread + 1500.0;

    const auto Suits = [&](const FVector& Point, double Spread)
    {
        const double Distance = FVector::Dist2D(Point, Context.PlayerLocation);
        if (Distance < Clear || Distance > WildForgetDistance(Row) - Spread || IsExcluded(Point, 0.0, Spread + 500.0))
        {
            return false;
        }
        if (!bUnderCover && !IsUnseen(Context, Row, Point, Spread + 200.0))
        {
            return false;
        }
        const FTNWKWildlifeKill* Kill = Kills.FindByPredicate([&](const FTNWKWildlifeKill& Each) { return Each.SpeciesId == Row.SpeciesId && FVector::DistSquared2D(Each.Location, Point) < FMath::Square(15000.0); });
        return Kill == nullptr;
    };

    if (Row.IsWater())
    {
        // All of them, from a random one on: a long creek is many areas and only a few are near the player.
        const int32 First = Areas.Num() > 0 ? Random.RandRange(0, Areas.Num() - 1) : 0;
        for (int32 Try = 0; Try < Areas.Num(); ++Try)
        {
            const int32 Index = (First + Try) % Areas.Num();
            const FTNWKWildlifeArea& Area = Areas[Index];
            const bool bTaken = Groups.ContainsByPredicate([&](const FTNWKWildlifeGroup& Group) { return Group.bActive && Group.Area == Index && Group.Species == SpeciesIndex; });
            if ((static_cast<int32>(Area.Kind) & Row.Habitats) != 0 && !bTaken && Suits(Area.Centre, FMath::Min(static_cast<double>(Row.Spread), Area.Radius)))
            {
                OutPoint = Area.Centre;
                OutArea = Index;
                return true;
            }
        }
        return false;
    }

    const double Travel = Context.PlayerVelocity.Size2D();
    const FVector Centre = Context.PlayerLocation + Context.PlayerVelocity.GetClampedToMaxSize2D(1500.0) * 2.0;
    const double Inner = FMath::Max(Clear, Row.DrawDistance * 0.35);
    const double Outer = Row.DrawDistance * 1.2;
    for (int32 Try = 0; Try < 6; ++Try)
    {
        // Riding: mostly ahead and to the sides, where you will come to it.
        const float Bearing = Travel > 200.0
            ? static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Context.PlayerVelocity.Y, Context.PlayerVelocity.X))) + Rand(-135.0f, 135.0f)
            : Rand(-180.0f, 180.0f);
        const FVector Point = Centre + WildDirection(Bearing) * FMath::Lerp(Inner, Outer, static_cast<double>(Random.FRand()));
        if (!Suits(Point, Row.Spread) || !LivesAt(Row, Point))
        {
            continue;
        }
        const double Room = Row.IsBird() ? 2500.0 : 4500.0;
        if (Groups.ContainsByPredicate([&](const FTNWKWildlifeGroup& Group) { return Group.bActive && FVector::DistSquared2D(Group.Centroid, Point) < FMath::Square(Room); }))
        {
            continue;
        }
        if (Ground != nullptr && Ground->FindGround(FVector(Point.X, Point.Y, Context.PlayerLocation.Z), 9000.0, 18000.0, OutPoint))
        {
            return true;
        }
    }
    return false;
}

void FTNWKWildlifeSimulation::TrySpawn(const FTNWKWildlifeContext& Context, bool bUnderCover)
{
    const int32 WantGroups = FMath::RoundToInt32(Settings.MaxGroups * FMath::Lerp(0.4f, 1.0f, FMath::Clamp(Context.WeatherActivity, 0.0f, 1.0f)));
    if (GetGroupCount() >= WantGroups || Agents.Num() >= Settings.MaxAgents)
    {
        return;
    }
    const int32 Chosen = ChooseSpecies(Context);
    if (Chosen == INDEX_NONE)
    {
        return;
    }
    FVector Point;
    int32 Area = INDEX_NONE;
    if (!ChooseSpawnPoint(Chosen, Context, bUnderCover, Point, Area))
    {
        return;
    }
    const FTNWKWildlifeSeasonRow& Season = Species[Chosen].Row(Context.Season);
    const int32 Count = FMath::Min(Random.RandRange(FMath::Max(Season.MinGroup, 1), FMath::Max(Season.MaxGroup, Season.MinGroup)), Settings.MaxAgents - Agents.Num());
    const int32 Added = AddGroup(Chosen, Point, Count, Context.Season);
    if (Added != INDEX_NONE)
    {
        Groups[Added].Area = Area;
    }
}

int32 FTNWKWildlifeSimulation::AddGroup(int32 SpeciesIndex, const FVector& Location, int32 Count, ETNWKSeason Season)
{
    if (!Species.IsValidIndex(SpeciesIndex) || Count <= 0 || Agents.Num() >= AgentCapacity || IsExcluded(Location))
    {
        return INDEX_NONE;
    }
    const int32 Index = Groups.IndexOfByPredicate([](const FTNWKWildlifeGroup& Group) { return !Group.bActive; });
    if (Index == INDEX_NONE)
    {
        return INDEX_NONE;
    }
    const FTNWKWildlifeSpecies& Row = Species[SpeciesIndex];
    FTNWKWildlifeGroup& Group = Groups[Index];
    Group = FTNWKWildlifeGroup();
    Group.bActive = true;
    Group.Serial = NextSerial++;
    Group.Species = SpeciesIndex;
    Group.Home = Location;
    Group.Centroid = Location;
    Group.StateFor = Rand(8.0f, 50.0f);
    Group.ThinkIn = Rand(0.0f, 0.2f);
    if (Row.IsWater())
    {
        Group.Area = Areas.IndexOfByPredicate([&Location](const FTNWKWildlifeArea& Area) { return Area.IsWater() && Area.Contains2D(Location); });
    }

    const bool bSoars = Row.Body == ETNWKWildlifeBody::Raptor;
    if (bSoars)
    {
        Group.State = ETNWKWildlifeState::Flying;
        Group.FlightHeight = Row.CruiseHeight * Rand(0.85f, 1.2f);
        Group.FlightTarget = Group.FlightHeight;
        Group.FlightGround = Location.Z;
        Group.FlightCentre = Location + FVector(0.0, 0.0, Group.FlightHeight);
        Group.FlightYaw = Rand(-180.0f, 180.0f);
        Group.FlightSpeed = Row.WalkSpeed;
        Group.FlightCurl = FMath::RadiansToDegrees(Row.WalkSpeed / Rand(2600.0f, 4800.0f)) * (Random.FRand() < 0.5f ? -1.0f : 1.0f);
        Group.StateFor = Rand(30.0f, 70.0f);
    }

    const float Facing = Rand(-180.0f, 180.0f);
    for (int32 Member = 0; Member < Count && Agents.Num() < AgentCapacity; ++Member)
    {
        FTNWKWildlifeAgent& Agent = Agents.AddDefaulted_GetRef();
        Agent.Id = NextId++;
        Agent.Species = SpeciesIndex;
        Agent.Group = Index;
        Agent.State = Group.State;
        Agent.Offset = Count == 1 ? FVector::ZeroVector : WildDirection(Rand(-180.0f, 180.0f)) * (Row.Spread * FMath::Sqrt(static_cast<double>(Random.FRand())));
        Agent.Offset.Z = Row.IsBird() ? Rand(-150.0f, 150.0f) : 0.0f;
        Agent.Position = FVector(Location.X + Agent.Offset.X, Location.Y + Agent.Offset.Y, Location.Z);
        FVector Found;
        const bool bWater = Row.IsWater();
        if (IsExcluded(Agent.Position) || (!bWater && !bSoars && (Ground == nullptr || !Ground->FindGround(Agent.Position, 1500.0, 3000.0, Found))))
        {
            Agent.Offset *= 0.1;
            Agent.Position = FVector(Location.X + Agent.Offset.X, Location.Y + Agent.Offset.Y, Location.Z);
        }
        else if (!bWater && !bSoars)
        {
            Agent.Position.Z = Found.Z;
        }
        Agent.GroundZ = Agent.Position.Z;
        if (bSoars)
        {
            Agent.Position.Z = Group.FlightCentre.Z;
            Agent.bAirborne = true;
            Agent.Speed = Row.WalkSpeed;
            Agent.GroundZ = Location.Z;
        }
        Agent.Goal = Agent.Position;
        Agent.Yaw = bSoars ? Group.FlightYaw : Facing + Rand(-80.0f, 80.0f);
        Agent.Scale = Season == ETNWKSeason::Summer && Member > 0 && Random.FRand() < Row.SummerYoung ? Rand(0.55f, 0.68f) : Rand(0.92f, 1.07f);
        Agent.Phase = Random.FRand();
        Agent.HeadDown = Row.IsGround() && Random.FRand() < 0.7f ? 1.0f : 0.0f;
        Agent.ActIn = Rand(0.5f, 8.0f);
        Agent.ProbeIn = Rand(0.0f, 0.5f);
        Agent.Tier = ETNWKWildlifeTier::Mid;
        ++Group.Count;
    }
    return Index;
}

// ---- Hunting -------------------------------------------------------------------------------------

int32 FTNWKWildlifeSimulation::FindOnLine(const FVector& Start, const FVector& End) const
{
    int32 Best = INDEX_NONE;
    double BestDistance = UE_DOUBLE_BIG_NUMBER;
    for (const FTNWKWildlifeAgent& Agent : Agents)
    {
        const FTNWKWildlifeSpecies& Row = Species[Agent.Species];
        if (!WildIsAlive(Agent.State) || Row.Body == ETNWKWildlifeBody::Fish)
        {
            continue;
        }
        const double Size = Row.Size * Agent.Scale;
        const FVector Middle = Agent.Position + FVector(0.0, 0.0, Row.IsBird() ? 0.0 : Size * 0.7);
        const double Reach = Row.IsBird() ? Size * 0.6 : Size * 0.5;
        const double Along = FVector::DistSquared(Start, Middle);
        if (FMath::PointDistToSegmentSquared(Middle, Start, End) < FMath::Square(Reach) && Along < BestDistance)
        {
            BestDistance = Along;
            Best = Agent.Id;
        }
    }
    return Best;
}

bool FTNWKWildlifeSimulation::Down(int32 AgentId)
{
    FTNWKWildlifeAgent* Agent = Agents.FindByPredicate([AgentId](const FTNWKWildlifeAgent& Each) { return Each.Id == AgentId; });
    if (Agent == nullptr || !WildIsAlive(Agent->State))
    {
        return false;
    }
    Agent->State = ETNWKWildlifeState::Dying;
    Agent->StateTime = 0.0f;
    if (Kills.Num() == 32)
    {
        Kills.RemoveAt(0, EAllowShrinking::No);
    }
    FTNWKWildlifeKill& Kill = Kills.AddDefaulted_GetRef();
    Kill.SpeciesId = Species[Agent->Species].SpeciesId;
    Kill.Location = Agent->Position;
    return true;
}

// ---- Reading -------------------------------------------------------------------------------------

int32 FTNWKWildlifeSimulation::GetGroupCount() const
{
    int32 Count = 0;
    for (const FTNWKWildlifeGroup& Group : Groups)
    {
        Count += Group.bActive ? 1 : 0;
    }
    return Count;
}

int32 FTNWKWildlifeSimulation::FindSpecies(FName SpeciesId) const
{
    return Species.IndexOfByPredicate([SpeciesId](const FTNWKWildlifeSpecies& Row) { return Row.SpeciesId == SpeciesId; });
}

uint32 FTNWKWildlifeSimulation::Hash() const
{
    uint32 Result = static_cast<uint32>(Agents.Num());
    for (const FTNWKWildlifeAgent& Agent : Agents)
    {
        const double Values[] = { Agent.Position.X, Agent.Position.Y, Agent.Position.Z, static_cast<double>(Agent.Yaw), static_cast<double>(Agent.Id), static_cast<double>(Agent.State) };
        Result = FCrc::MemCrc32(Values, sizeof(Values), Result);
    }
    return Result;
}

SIZE_T FTNWKWildlifeSimulation::GetAllocatedBytes() const
{
    return Species.GetAllocatedSize() + Areas.GetAllocatedSize() + Exclusions.GetAllocatedSize() + Agents.GetAllocatedSize()
        + Groups.GetAllocatedSize() + Events.GetAllocatedSize() + Kills.GetAllocatedSize() + Noises.GetAllocatedSize();
}

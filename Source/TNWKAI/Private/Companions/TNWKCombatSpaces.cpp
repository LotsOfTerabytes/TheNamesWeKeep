// The Names We Keep: an unofficial fan concept. Original work.

#include "Companions/TNWKCombatSpaces.h"

FTNWKCombatSpaces::FTNWKCombatSpaces()
{
    Spaces.Reserve(MaxSpaces);
}

void FTNWKCombatSpaces::Tick(float DeltaSeconds)
{
    for (int32 Index = Spaces.Num() - 1; Index >= 0; --Index)
    {
        if (!Spaces[Index].bAuthored)
        {
            Spaces[Index].SecondsLeft -= DeltaSeconds;
            if (Spaces[Index].SecondsLeft <= 0.0f)
            {
                Spaces.RemoveAtSwap(Index, EAllowShrinking::No);
            }
        }
    }
}

void FTNWKCombatSpaces::Clear()
{
    Spaces.Reset();
}

FTNWKCombatSpace* FTNWKCombatSpaces::MakeRoom()
{
    if (Spaces.Num() < MaxSpaces)
    {
        return &Spaces.AddDefaulted_GetRef();
    }
    // Full: the oldest fired line gives way first. Fired lines begin inside a fighter's sphere, so the fight stays covered.
    FTNWKCombatSpace* Oldest = nullptr;
    for (FTNWKCombatSpace& Space : Spaces)
    {
        const bool bLine = !Space.bAuthored && !Space.Start.Equals(Space.End);
        if (bLine && (Oldest == nullptr || Space.SecondsLeft < Oldest->SecondsLeft))
        {
            Oldest = &Space;
        }
    }
    if (Oldest != nullptr)
    {
        *Oldest = FTNWKCombatSpace();
    }
    return Oldest;
}

void FTNWKCombatSpaces::AddAuthored(FName Id, const FVector& Centre, double Radius)
{
    RemoveAuthored(Id);
    // Authored volumes are few and must always hold, so they may go past the cap.
    FTNWKCombatSpace* Room = MakeRoom();
    FTNWKCombatSpace& Space = Room != nullptr ? *Room : Spaces.AddDefaulted_GetRef();
    Space.Id = Id;
    Space.Start = Centre;
    Space.End = Centre;
    Space.Radius = Radius;
    Space.bAuthored = true;
}

void FTNWKCombatSpaces::RemoveAuthored(FName Id)
{
    Spaces.RemoveAll([Id](const FTNWKCombatSpace& Space) { return Space.bAuthored && Space.Id == Id; });
}

void FTNWKCombatSpaces::NoteFighter(FName Id, const FVector& Location)
{
    FTNWKCombatSpace* Space = Spaces.FindByPredicate([Id](const FTNWKCombatSpace& Each) { return !Each.bAuthored && Each.Id == Id && Each.Start.Equals(Each.End); });
    if (Space == nullptr)
    {
        Space = MakeRoom();
    }
    if (Space != nullptr)
    {
        Space->Id = Id;
        Space->Start = Location;
        Space->End = Location;
        Space->Radius = CombatantRadius;
        Space->SecondsLeft = KeepSeconds;
        return;
    }
    // Sixteen fighters already: widen the nearest space to hold this one, rather than leave them outside.
    FTNWKCombatSpace* Nearest = nullptr;
    for (FTNWKCombatSpace& Each : Spaces)
    {
        if (!Each.bAuthored && (Nearest == nullptr || FVector::DistSquared(Each.Start, Location) < FVector::DistSquared(Nearest->Start, Location)))
        {
            Nearest = &Each;
        }
    }
    if (Nearest != nullptr)
    {
        Nearest->Radius = FMath::Max(Nearest->Radius, FVector::Dist(Nearest->Start, Location) + CombatantRadius);
        Nearest->SecondsLeft = KeepSeconds;
    }
}

void FTNWKCombatSpaces::NoteShot(const FVector& From, const FVector& Direction)
{
    const FVector End = From + Direction.GetSafeNormal() * ShotLength;
    // A volley down the same line is one space.
    FTNWKCombatSpace* Space = Spaces.FindByPredicate([&](const FTNWKCombatSpace& Each)
    {
        return !Each.bAuthored && !Each.Start.Equals(Each.End) && Each.Start.Equals(From, ShotRadius * 0.4) && Each.End.Equals(End, ShotRadius * 0.6);
    });
    if (Space == nullptr)
    {
        Space = MakeRoom();
    }
    if (Space != nullptr)
    {
        Space->Start = From;
        Space->End = End;
        Space->Radius = ShotRadius;
        Space->SecondsLeft = KeepSeconds;
    }
}

void FTNWKCombatSpaces::AddShelter(const FVector& Centre, double Radius)
{
    FTNWKCombatSpace& Shelter = Shelters.AddDefaulted_GetRef();
    Shelter.Start = Centre;
    Shelter.End = Centre;
    Shelter.Radius = Radius;
}

double FTNWKCombatSpaces::DistanceTo(const FTNWKCombatSpace& Space, const FVector& Point)
{
    const FVector Nearest = Space.Start.Equals(Space.End) ? Space.Start : FMath::ClosestPointOnSegment(Point, Space.Start, Space.End);
    return FMath::Max(0.0, FVector::Dist(Nearest, Point) - Space.Radius);
}

bool FTNWKCombatSpaces::IsInShelter(const FVector& Point) const
{
    return Shelters.ContainsByPredicate([&Point](const FTNWKCombatSpace& Shelter) { return FVector::DistSquared(Shelter.Start, Point) < FMath::Square(Shelter.Radius); });
}

bool FTNWKCombatSpaces::IsInside(const FVector& Point) const
{
    return Spaces.ContainsByPredicate([&Point](const FTNWKCombatSpace& Space) { return DistanceTo(Space, Point) <= 0.0; }) && !IsInShelter(Point);
}

double FTNWKCombatSpaces::DistanceTo(const FVector& Point) const
{
    double Best = UE_DOUBLE_BIG_NUMBER;
    for (const FTNWKCombatSpace& Space : Spaces)
    {
        Best = FMath::Min(Best, DistanceTo(Space, Point));
    }
    return Best;
}

bool FTNWKCombatSpaces::Crosses(const FVector& A, const FVector& B) const
{
    for (const FTNWKCombatSpace& Space : Spaces)
    {
        FVector OnWay;
        FVector OnSpace;
        FMath::SegmentDistToSegmentSafe(A, B, Space.Start, Space.End, OnWay, OnSpace);
        if (FVector::DistSquared(OnWay, OnSpace) < FMath::Square(Space.Radius))
        {
            return true;
        }
    }
    return false;
}

bool FTNWKCombatSpaces::MayPlace(FName PersonId, const FVector& Point) const
{
    return PersonId != ChildId() || IsInShelter(Point) || DistanceTo(Point) >= ChildClear;
}

bool FTNWKCombatSpaces::MayWalk(FName PersonId, TConstArrayView<FVector> Path) const
{
    if (PersonId != ChildId())
    {
        return true;
    }
    for (int32 Index = 0; Index < Path.Num(); ++Index)
    {
        if (IsInside(Path[Index]) || (Index > 0 && Crosses(Path[Index - 1], Path[Index]) && !(IsInShelter(Path[Index - 1]) && IsInShelter(Path[Index]))))
        {
            return false;
        }
    }
    return true;
}

bool FTNWKCombatSpaces::MayStartFight(const FVector& Point, const TOptional<FVector>& ChildLocation) const
{
    return !IsInShelter(Point) && (!ChildLocation.IsSet() || FVector::DistSquared(Point, ChildLocation.GetValue()) >= FMath::Square(ChildNoSpawn));
}

FTNWKEvacuation FTNWKCombatSpaces::PlanEvacuation(const FVector& Child, TConstArrayView<FVector> Guardians) const
{
    FTNWKEvacuation Best;
    int32 Guardian = INDEX_NONE;
    for (int32 Index = 0; Index < Guardians.Num(); ++Index)
    {
        if (Guardian == INDEX_NONE || FVector::DistSquared(Guardians[Index], Child) < FVector::DistSquared(Guardians[Guardian], Child))
        {
            Guardian = Index;
        }
    }
    if (Guardian == INDEX_NONE)
    {
        return Best; // Never sent off alone.
    }

    const auto Consider = [&](const FVector& Point, bool bShelter)
    {
        const double ByChild = FVector::Dist2D(Child, Point) / ChildSpeed;
        const double ByAdult = FVector::Dist2D(Guardians[Guardian], Point) / AdultSpeed;
        const float Seconds = static_cast<float>(FMath::Max(ByChild, ByAdult));
        // A door to shut is worth a second or two more than open ground.
        const float Worth = Seconds - (bShelter ? 2.0f : 0.0f);
        const float BestWorth = Best.Seconds - (Best.bShelter ? 2.0f : 0.0f);
        if (Seconds <= EvacuateSeconds && (!Best.bReachable || Worth < BestWorth))
        {
            Best.bReachable = true;
            Best.Destination = Point;
            Best.Guardian = Guardian;
            Best.bShelter = bShelter;
            Best.Seconds = Seconds;
        }
    };
    for (const FTNWKCombatSpace& Shelter : Shelters)
    {
        Consider(Shelter.Start, true);
    }
    for (int32 Bearing = 0; Bearing < 24; ++Bearing)
    {
        const double Angle = UE_DOUBLE_TWO_PI * Bearing / 24.0;
        const FVector Way(FMath::Cos(Angle), FMath::Sin(Angle), 0.0);
        double Nearest = DistanceTo(Child);
        for (double Along = 0.0; Along <= ChildSpeed * EvacuateSeconds; Along += 200.0)
        {
            const FVector Point = Child + Way * Along;
            const double Distance = DistanceTo(Point);
            if (Distance + 50.0 < Nearest)
            {
                break; // That way lies the fight.
            }
            Nearest = Distance;
            if (Distance > ChildSafe)
            {
                Consider(Point, false);
                break;
            }
        }
    }
    return Best;
}

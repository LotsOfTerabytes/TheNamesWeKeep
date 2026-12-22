// The Names We Keep: an unofficial fan concept. Original work.
// US-AI-03: where a fight is, and keeping Archie out of it (D-CH-15). Plain code with no actor.
//
// A combat space is an authored volume, a 60 m sphere round anyone fighting, or a 5 m capsule along a fired line
// out to 150 m. Dynamic spaces last 30 s after their last event. Shelters are carved out of every space.
// The rules key on the person ID "archie", so they hold in 1910 too.

#pragma once

#include "CoreMinimal.h"

struct TNWKAI_API FTNWKCombatSpace
{
    FName Id;
    FVector Start = FVector::ZeroVector;
    /** The same as Start for a sphere. */
    FVector End = FVector::ZeroVector;
    double Radius = 0.0;
    /** Authored spaces stay until removed. */
    bool bAuthored = false;
    float SecondsLeft = 0.0f;
};

/** Where a child and the nearest adult go when a fight starts near. */
struct TNWKAI_API FTNWKEvacuation
{
    bool bReachable = false;
    FVector Destination = FVector::ZeroVector;
    /** Index into the guardians given; INDEX_NONE when none is near enough. */
    int32 Guardian = INDEX_NONE;
    bool bShelter = false;
    float Seconds = 0.0f;
};

class TNWKAI_API FTNWKCombatSpaces
{
public:
    static constexpr int32 MaxSpaces = 16;
    static constexpr double CombatantRadius = 6000.0;
    static constexpr double ShotRadius = 500.0;
    static constexpr double ShotLength = 15000.0;
    static constexpr float KeepSeconds = 30.0f;
    /** Archie is never placed within this of a space. */
    static constexpr double ChildClear = 4000.0;
    /** No fight may start within this of him in free roam. */
    static constexpr double ChildNoSpawn = 15000.0;
    /** A space this near sends him to shelter; a space already reaches 60 m from anyone fighting. */
    static constexpr double ChildAlarm = 500.0;
    /** Open ground this far outside every space will do as somewhere to go. */
    static constexpr double ChildSafe = 800.0;
    static constexpr float EvacuateSeconds = 10.0f;
    static constexpr float ChildSpeed = 400.0f;
    static constexpr float AdultSpeed = 560.0f;

    static FName ChildId() { return FName(TEXT("archie")); }

    FTNWKCombatSpaces();

    void Tick(float DeltaSeconds);
    void Clear();

    void AddAuthored(FName Id, const FVector& Centre, double Radius);
    void RemoveAuthored(FName Id);
    /** Call while someone is fighting; keyed, so a moving fighter drags one space along. */
    void NoteFighter(FName Id, const FVector& Location);
    void NoteShot(const FVector& From, const FVector& Direction);
    /** A solid room with a door that shuts: never part of a space. */
    void AddShelter(const FVector& Centre, double Radius);

    bool IsInside(const FVector& Point) const;
    bool IsInShelter(const FVector& Point) const;
    /** Centimetres to the nearest space, 0 inside one, very large when there is none. */
    double DistanceTo(const FVector& Point) const;
    /** True when any part of the way from A to B lies in a space. */
    bool Crosses(const FVector& A, const FVector& B) const;
    bool HasAny() const { return Spaces.Num() > 0; }
    const TArray<FTNWKCombatSpace>& GetSpaces() const { return Spaces; }

    // ---- Archie ----
    /** May this person be spawned, moved or sent here? Always true for anyone but Archie. */
    bool MayPlace(FName PersonId, const FVector& Point) const;
    /** May Archie walk this path? */
    bool MayWalk(FName PersonId, TConstArrayView<FVector> Path) const;
    /** May a free-roam fight start here, with Archie at ChildLocation (unset when he is not in the world)? */
    bool MayStartFight(const FVector& Point, const TOptional<FVector>& ChildLocation) const;
    /** The nearest shelter or way out that he and an adult can both reach in ten seconds. */
    FTNWKEvacuation PlanEvacuation(const FVector& Child, TConstArrayView<FVector> Guardians) const;

private:
    static double DistanceTo(const FTNWKCombatSpace& Space, const FVector& Point);
    FTNWKCombatSpace* MakeRoom();

    TArray<FTNWKCombatSpace> Spaces;
    TArray<FTNWKCombatSpace> Shelters;
};

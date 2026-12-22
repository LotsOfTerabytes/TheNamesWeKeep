#pragma once

// How a horse finds its way when nobody steers it, and how it minds its feet when somebody does.
//
// Route: a navmesh path when the map has one, else straight at the goal. On top of either, the horse looks about: it
// sweeps its own body ahead and, when that is blocked, a fan to both sides, picks the clear way nearest to where it
// wants to go, and keeps to that side until the straight way opens. That rounds buildings and corners without a navmesh.

#include "CoreMinimal.h"
#include "CollisionQueryParams.h"

class AActor;
class ATNWKHorse;

/** What lies ahead along one direction. */
struct TNWKHORSES_API FTNWKHorseAhead
{
    /** Clear travel for the horse's nose, in metres. */
    float ClearMetres = 0.0f;
    bool bBlocked = false;
    /** The obstacle meets the horse at a slant it slides along rather than stops at. */
    bool bGlancing = false;
    FVector HitPoint = FVector::ZeroVector;
    FVector HitNormal = FVector::ZeroVector;
};

/** A low thing the horse could jump, measured from in front. */
struct TNWKHORSES_API FTNWKHorseFence
{
    float DistanceMetres = 0.0f;
    float HeightMetres = 0.0f;
    float DepthMetres = 0.0f;
    /** Ground after it relative to ground before; negative drops. */
    float LandingRiseMetres = 0.0f;
    /** Angle between the approach and square-on. */
    float SlantDegrees = 0.0f;
    bool bClearAbove = false;
};

struct TNWKHORSES_API FTNWKHorseNavigator
{
    static constexpr int32 FanCount = 9;
    static constexpr float MaxFenceMetres = 1.1f;

    // --- Pure rules (TNWK.Horses.Navigation) ---

    /** The fan's angles from the wanted direction, nearest first, right before left. */
    static float FanAngle(int32 Index);

    /**
     * Picks a direction from the fan. ClearMetres holds one reading per FanAngle. CommittedSide is -1, 0 or 1 and is
     * updated: once the horse goes round one side it stays with it. Returns false when every way is shut.
     */
    static bool ChooseWay(TConstArrayView<float> ClearMetres, float NeededMetres, int32& CommittedSide, float& OutOffsetDegrees);

    /** The fastest speed from which the horse can still stop in this much clear ground. */
    static float SpeedToStopWithin(float ClearMetres);

    /** Upward speed for a clean jump, or 0 when the horse should not jump this. Speed is ground speed. */
    static float JumpSpeedFor(const FTNWKHorseFence& Fence, float SpeedMetresPerSecond);

    /** Where, before the fence, a horse at this speed leaves the ground. */
    static float TakeOffDistanceMetres(float SpeedMetresPerSecond, float JumpSpeedMetresPerSecond);

    // --- World queries ---

    static FTNWKHorseAhead LookAhead(const ATNWKHorse& Horse, float WorldYaw, float DistanceMetres, const FCollisionQueryParams& Params);

    /** Metres of sound ground ahead before a drop no horse would take; DistanceMetres if there is none. */
    static float GroundAheadMetres(const ATNWKHorse& Horse, float WorldYaw, float DistanceMetres, const FCollisionQueryParams& Params);

    /** Measures the thing a LookAhead hit. False if it is not fence-like. */
    static bool MeasureFence(const ATNWKHorse& Horse, float WorldYaw, const FTNWKHorseAhead& Ahead, const FCollisionQueryParams& Params, FTNWKHorseFence& OutFence);
};

/** One journey: a goal, the route to it, and the side the horse is going round. Owned by whoever is taking the horse there. */
struct TNWKHORSES_API FTNWKHorseJourney
{
    void Reset();

    /**
     * The heading to take now. Finds the route again every few seconds or when the goal moves. bOutShut is true when
     * there is no way on at this moment. With bUseRoute off it only looks about, for a goal that never stops moving.
     */
    float SteerTowards(ATNWKHorse& Horse, const FVector& Goal, float DeltaSeconds, const FCollisionQueryParams& Params, bool bUseRoute, bool& bOutShut);

private:
    void FindRoute(ATNWKHorse& Horse, const FVector& Goal);

    TArray<FVector> Route;
    int32 NextPoint = 0;
    FVector RouteGoal = FVector::ZeroVector;
    float SinceRoute = 1000.0f;
    int32 Side = 0;
    FVector LastSpot = FVector::ZeroVector;
    float StillFor = 0.0f;
};

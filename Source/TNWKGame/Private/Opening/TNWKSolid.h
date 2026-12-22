// What stops a body, and how a person finds a way round it. Finished art has no collision of its own (TNWKArt), so solid
// things get plain unseen boxes here. The camera ignores them: only walls and land may push it about.

#pragma once

#include "CoreMinimal.h"

class UBoxComponent;
class USceneComponent;
class UStaticMeshComponent;
class UWorld;

namespace TNWKSolid
{
    /** An unseen block, by its middle and full size, moving with On. */
    UBoxComponent* Box(USceneComponent* On, const FVector& Middle, const FVector& Size);
    /** A block round a finished thing. Share trims it, so that shoulders brush past what looks clear. Null for a null thing. */
    UBoxComponent* Fit(UStaticMeshComponent* Thing, const FVector& Share = FVector(0.92, 0.92, 1.0));

    /** Whether a person could stand here. Other people and horses don't count: they move. */
    bool IsClear(const UWorld& World, const FVector& Feet, double Radius);
    /** Whether a person could walk straight from one place to the other. */
    bool IsOpen(const UWorld& World, const FVector& From, const FVector& To, double Radius);
    /**
     * The corners of a way round whatever stands between, ending at To. Straight there when that is open, and also when no way
     * is found: a scene that needs somebody somewhere must never wait for ever.
     */
    TArray<FVector> FindWay(const UWorld& World, const FVector& From, const FVector& To, double Radius);
}

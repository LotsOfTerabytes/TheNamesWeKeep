// The Names We Keep: unofficial fan concept. Original work.

#pragma once

#include "CoreMinimal.h"

class AActor;
class UWorld;

/** Finds the ground for a foot. Asked about once or twice per step, never every frame. */
class TNWKANIMATION_API ITNWKGroundProbe
{
public:
    virtual ~ITNWKGroundProbe() = default;
    /** Ground near At (its height is a guess). False keeps the height the caller guessed. */
    virtual bool FindGround(const FVector& At, FVector& OutPoint, FVector& OutNormal) const = 0;
};

/** The real world, by a short downward trace. Make one on the stack each tick; it holds no state. */
class TNWKANIMATION_API FTNWKWorldGroundProbe : public ITNWKGroundProbe
{
public:
    FTNWKWorldGroundProbe(const UWorld* InWorld, const AActor* InIgnore, double InReachCm = 45.0)
        : World(InWorld), Ignore(InIgnore), ReachCm(InReachCm)
    {
    }
    virtual bool FindGround(const FVector& At, FVector& OutPoint, FVector& OutNormal) const override;

private:
    const UWorld* World;
    const AActor* Ignore;
    double ReachCm;
};

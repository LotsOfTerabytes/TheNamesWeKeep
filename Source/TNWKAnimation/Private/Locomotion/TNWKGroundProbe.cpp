// The Names We Keep: unofficial fan concept. Original work.

#include "Locomotion/TNWKGroundProbe.h"

#include "CollisionQueryParams.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

bool FTNWKWorldGroundProbe::FindGround(const FVector& At, FVector& OutPoint, FVector& OutNormal) const
{
    if (!World)
    {
        return false;
    }
    FCollisionQueryParams Params(SCENE_QUERY_STAT(TNWKFootGround), false, Ignore);
    FHitResult Hit;
    if (!World->LineTraceSingleByChannel(Hit, At + FVector(0.0, 0.0, ReachCm), At - FVector(0.0, 0.0, ReachCm), ECC_WorldStatic, Params)
        || Hit.bStartPenetrating || Hit.ImpactNormal.Z < 0.5)
    {
        return false;
    }
    OutPoint = Hit.ImpactPoint;
    OutNormal = Hit.ImpactNormal;
    return true;
}

// Finished art by name, from /Game/Art (docs/ART_OVERHAUL_PLAN.md). Anything not made yet answers null, and the caller
// keeps its grey-box. Run with -GreyBox to see the old shapes.

#pragma once

#include "CoreMinimal.h"

class AActor;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class USceneComponent;
class USkeletalMesh;
class UStaticMesh;
class UStaticMeshComponent;

namespace TNWKArt
{
    bool IsOn();
    UStaticMesh* Mesh(const TCHAR* Name);
    UMaterialInterface* Material(const TCHAR* Name);
    /** A person or a horse, skinned to the joints UTNWKGreyboxFigure moves. */
    USkeletalMesh* Figure(const FString& Name);
    /** The valley's ground, with the map of its roads, creek and woods. One instance, shared. */
    UMaterialInstanceDynamic* ValleyGround();
    /** The same ground for a ride map, whose one road runs north at this X. */
    UMaterialInstanceDynamic* RoadsideGround(double RoadX);

    /** One finished thing under Parent, with no collision of its own: the grey-box piece it covers keeps that. Null when it isn't made yet. */
    UStaticMeshComponent* Place(AActor& Owner, USceneComponent* Parent, const TCHAR* Mesh, const FVector& Location = FVector::ZeroVector,
        const FRotator& Rotation = FRotator::ZeroRotator, const FVector& Scale = FVector::OneVector);

    /** Many of one thing, each at its own level of detail. Collision, where it is wanted, is the caller's own simple shape. */
    UInstancedStaticMeshComponent* Scatter(AActor& Owner, USceneComponent* Parent, const TCHAR* Mesh, const TArray<FTransform>& At, bool bShadow, double Cull = 0.0);
}

// The Names We Keep: an unofficial fan concept. Original work.
// US-AI-04 Valley wildlife: TEMP grey-box figures for the animals, until the quadruped rigs land (US-HOR-01).
//
// Every animal is a few engine basic shapes, jointed at the neck, legs and wings, drawn as instances: one
// instanced component per shape and colour, whatever the number of animals. Nothing here decides anything;
// it reads FTNWKWildlifeSimulation. It must never ship (D-CH-16).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Wildlife/TNWKWildlifeTypes.h"
#include "TNWKWildlifePresenter.generated.h"

class FTNWKWildlifeSimulation;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UStaticMesh;

UCLASS(NotBlueprintable, NotPlaceable, Transient)
class ATNWKWildlifePresenter : public AActor
{
    GENERATED_BODY()

public:
    ATNWKWildlifePresenter();

    /** Draws this frame's animals. Allocates only when more are drawn than ever before. */
    void Draw(const FTNWKWildlifeSimulation& Simulation, const FVector& ViewLocation);

private:
    enum class EJoint : uint8 { Body, Head, FrontLeft, FrontRight, HindLeft, HindRight, WingLeft, WingRight, Tail };

    /** One shape of a figure. Lengths are in body sizes, so a species' Size scales the lot. */
    struct FPart
    {
        int32 Bucket = 0;
        EJoint Joint = EJoint::Body;
        FVector Pivot = FVector::ZeroVector;
        FTransform Local;
        /** Too fine to see far off. */
        bool bFine = false;
    };

    struct FBucket
    {
        int32 Shape = 0;
        int32 Colour = 0;
        TArray<FTransform> Transforms;
        int32 Used = 0;
        int32 Shown = 0;
    };

    void BuildFigures();
    int32 BucketFor(int32 Shape, int32 Colour);
    FTransform JointTransform(const FPart& Part, const FTNWKWildlifeAgent& Agent, const FTNWKWildlifeSpecies& Row) const;
    FTransform BodyTransform(const FTNWKWildlifeAgent& Agent, const FTNWKWildlifeSpecies& Row) const;
    UMaterialInterface* MaterialFor(int32 Colour);

    UPROPERTY(Transient)
    TArray<TObjectPtr<UInstancedStaticMeshComponent>> Components;

    /** Hard references, so the engine shapes are cooked into a packaged build. */
    UPROPERTY()
    TArray<TObjectPtr<UStaticMesh>> Shapes;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> PlainMaterial;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInterface>> Colours;

    TArray<FBucket> Buckets;
    TArray<FPart> Figures[static_cast<int32>(ETNWKWildlifeBody::Count)];
};

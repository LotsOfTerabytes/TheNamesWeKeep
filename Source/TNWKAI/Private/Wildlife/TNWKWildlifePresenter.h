// The Names We Keep: an unofficial fan concept. Original work.
// US-AI-04 Valley wildlife: draws the animals.
//
// Every animal is a few rigid pieces, jointed at the neck, legs and wings, drawn as instances: one instanced
// component per piece, whatever the number of animals. The pieces are painted meshes from /Game/Art
// (art/blender/animals.py). A species whose pieces are not there, or any species under -GreyBox, is drawn with
// TEMP engine shapes instead, which must never ship (D-CH-16). Nothing here decides anything; it reads
// FTNWKWildlifeSimulation.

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
    /** Skull rides on Head, the neck: only the painted grazers and hunters have one. */
    enum class EJoint : uint8 { Body, Head, Skull, FrontLeft, FrontRight, HindLeft, HindRight, WingLeft, WingRight, Tail };

    /** When a piece is drawn. */
    enum class EShown : uint8
    {
        Always,
        /** Too fine to see far off. */
        Near,
        /** Stands in for the near pieces, far off. */
        Far,
        Grounded,
        Airborne
    };

    /** A buck among does, a drake's mate: which of them wears a piece. */
    enum class EWorn : uint8 { All, Most, Others };

    /** One piece of a figure. Lengths are in body sizes, so a species' Size scales the lot. */
    struct FPart
    {
        int32 Bucket = 0;
        EJoint Joint = EJoint::Body;
        EShown Shown = EShown::Always;
        EWorn Worn = EWorn::All;
        FVector Pivot = FVector::ZeroVector;
        FTransform Local;
    };

    /** How one species is put together. */
    struct FFigure
    {
        FName Species;
        ETNWKWildlifeBody Body = ETNWKWildlifeBody::Deer;
        TArray<FPart> Parts;
        /** Where the neck turns; the skull's own joint is carried round it. */
        FVector Neck = FVector::ZeroVector;
        /** Degrees the neck goes down to feed, and the skull comes back up. */
        float Reach = 118.0f;
        float Nod = 0.0f;
        /** One grown animal in this many is the other kind; 0 for none. */
        int32 OtherEvery = 0;
    };

    struct FBucket
    {
        int32 Shape = 0;
        int32 Colour = 0;
        TArray<FTransform> Transforms;
        int32 Used = 0;
        int32 Shown = 0;
    };

    /** The species' figure, built the first time it is asked for. The reference holds until another is built. */
    const FFigure& FigureFor(const FTNWKWildlifeSpecies& Row);
    /** Painted pieces. False, with nothing added, if any is missing. */
    bool BuildPainted(FFigure& Figure);
    void BuildGrey(FFigure& Figure);
    int32 BucketFor(int32 Shape, int32 Colour, bool bShadow);
    FTransform JointTransform(const FPart& Part, const FFigure& Figure, const FTNWKWildlifeAgent& Agent, const FTNWKWildlifeSpecies& Row) const;
    FTransform BodyTransform(const FTNWKWildlifeAgent& Agent, const FTNWKWildlifeSpecies& Row) const;
    UMaterialInterface* MaterialFor(int32 Colour);

    UPROPERTY(Transient)
    TArray<TObjectPtr<UInstancedStaticMeshComponent>> Components;

    /** The engine's shapes, then the painted pieces. Hard references, so the engine's are cooked into a packaged build. */
    UPROPERTY()
    TArray<TObjectPtr<UStaticMesh>> Shapes;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> PlainMaterial;
    /** The grey-box coats, then the painted sheets. */
    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInterface>> Colours;

    TArray<FBucket> Buckets;
    TArray<FFigure> Figures;
};

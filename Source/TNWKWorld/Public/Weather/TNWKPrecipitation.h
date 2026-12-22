#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Math/RandomStream.h"
#include "Weather/TNWKWeatherTypes.h"
#include "TNWKPrecipitation.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMesh;

/**
 * Falling rain and snow around the camera, from engine shapes only (US-WLD-06). TEMP: GPU Niagara replaces it when the
 * effects art lands. One instanced draw for the drops and one for the splashes, no shadows, no translucency, no
 * collision; a few hundred instances moved in one batch each frame, and nothing at all when the sky is dry.
 *
 * Shelter: a small grid of heights around the camera, traced a few cells a frame and only as the player moves, says
 * where the first roof or ground is. Drops end there, so it stays dry under a porch and rains beyond the door.
 */
UCLASS(NotBlueprintable, Transient)
class TNWKWORLD_API ATNWKPrecipitation final : public AActor
{
    GENERATED_BODY()

public:
    ATNWKPrecipitation();

    struct FView
    {
        FVector Location = FVector::ZeroVector;
        /** 0 to 1. */
        float RainRate = 0.0f;
        float SnowRate = 0.0f;
        FTNWKWind Wind;
        /** The preset's share of particles (35%, 60%, 100%), times any cap. */
        float Density = 0.6f;
        /** Nothing falls anywhere near: indoors on a map whose roofs can't be traced. */
        bool bSuppressed = false;
    };

    /** Moves everything on by DeltaSeconds. The Weather Controller calls this once a frame. */
    void Advance(float DeltaSeconds, const FView& View);

    void InvalidateShelter();

    /** Drops shown in the last frame, for tests and the console. */
    int32 GetShownCount() const { return ShownCount; }

private:
    static constexpr int32 MaxDrops = 900;
    static constexpr int32 MaxSplashes = 48;
    static constexpr int32 GridSize = 16;
    static constexpr int32 TracesPerFrame = 24;

    struct FDrop
    {
        FVector Position = FVector::ZeroVector;
        float Phase = 0.0f;
        /** 0.85 to 1.15, so no two fall alike. */
        float Pace = 1.0f;
    };

    struct FSplash
    {
        FVector Position = FVector::ZeroVector;
        float Age = 1.0f;
    };

    struct FShelterCell
    {
        int32 X = MIN_int32;
        int32 Y = MIN_int32;
        float Height = 0.0f;
        bool bStale = false;
    };

    void EnsureInstances();
    void UpdateShelter(const FVector& ViewLocation);
    /** The first roof or ground under the sky at a point. False while it hasn't been traced. */
    bool FindShelter(const FVector& Point, float& OutHeight) const;
    void Respawn(FDrop& Drop, const FVector& ViewLocation, bool bAnyHeight);
    void Hide();

    UPROPERTY(VisibleAnywhere, Category = "TNWK|Weather")
    TObjectPtr<UInstancedStaticMeshComponent> Drops;

    UPROPERTY(VisibleAnywhere, Category = "TNWK|Weather")
    TObjectPtr<UInstancedStaticMeshComponent> Splashes;

    TArray<FDrop> DropStates;
    TArray<FTransform> DropTransforms;
    TArray<FSplash> SplashStates;
    TArray<FTransform> SplashTransforms;
    FShelterCell Shelter[GridSize * GridSize];
    int32 ShelterCursor = 0;
    int32 NextSplash = 0;
    int32 ShownCount = 0;
    bool bShowing = false;
    bool bSnowShape = false;
    float Clock = 0.0f;
    FRandomStream Random;
};

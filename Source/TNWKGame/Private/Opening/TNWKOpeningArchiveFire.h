// The Names We Keep: unofficial fan concept. The records archive at Black Creek burning (C5_04), outside and in, and the snow and
// ash that fall in Chapter Five. TEMP, made the way the bunkhouse's fire is (TNWKOpeningBlaze): the Fire System (US-GPL) takes it over.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TNWKOpeningArchiveFire.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;

/**
 * Stands where SM_Archive does, its front to -y. It takes hold at the far end of the roof and comes along it towards the door as its
 * level rises. Every flicker is slow and shallow (under eight percent, under twice a second), so nothing here can count as a flash.
 */
UCLASS(NotBlueprintable)
class ATNWKOpeningArchiveFire : public AActor
{
    GENERATED_BODY()

public:
    ATNWKOpeningArchiveFire();
    virtual void Tick(float DeltaSeconds) override;

    /** Round the building, as seen from its yard. */
    void BuildOutside();
    /** In the records hall: a floor of this size, the fire at its -x end. */
    void BuildInside(const FVector& Inner);
    /** 0 is out, 1 is all of it. It grows towards this unless told to be there at once. */
    void SetLevel(float InLevel, bool bAtOnce = false);
    float GetLevel() const { return Level; }
    /** The leaf stands open on the light inside. */
    void SetDoorOpen(bool bOpen);
    /** Burnt out: smoke, and no fire. */
    void SetSmoulder(bool bOn);

    /** The door, from the middle of the building: its sill. */
    static inline const FVector DoorAt = FVector(270, -450, 0);

private:
    struct FTongue
    {
        TWeakObjectPtr<UStaticMeshComponent> Mesh;
        FVector Size = FVector::OneVector;
        /** The level at which it catches. */
        float From = 0.0f;
    };
    struct FCrack
    {
        TWeakObjectPtr<UStaticMeshComponent> Mesh;
        TWeakObjectPtr<UMaterialInstanceDynamic> Material;
        float From = 0.0f;
        float Glow = 1.0f;
    };
    struct FPuff
    {
        TWeakObjectPtr<UStaticMeshComponent> Mesh;
        TWeakObjectPtr<UMaterialInstanceDynamic> Material;
        FVector From = FVector::ZeroVector;
        float Life = 6.0f;
        float Age = 0.0f;
        float Size = 200.0f;
        float Starts = 0.0f;
        /** How far it goes in its life. */
        FVector Drift = FVector::ZeroVector;
    };
    void Tongue(const FVector& Foot, const FVector& Size, float From, float Glow);
    void Crack(const FVector& At, const FVector& Size, float From, float Glow);
    void Puff(const FVector& From, float Size, float Life, float Starts, const FVector& Drift);
    UPointLightComponent* Light(const FVector& At, float Radius, bool bShadow);
    void Show();

    TArray<FTongue> Tongues;
    TArray<FCrack> Cracks;
    TArray<FPuff> Puffs;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInstanceDynamic>> Materials;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> Doorway;
    UPROPERTY(Transient)
    TObjectPtr<UPointLightComponent> NearLight;
    UPROPERTY(Transient)
    TObjectPtr<UPointLightComponent> HighLight;
    float Level = 0.0f;
    float Wanted = 0.0f;
    float Age = 0.0f;
    bool bOpen = false;
    bool bInside = false;
    bool bSmoulder = false;
};

/** Flakes in the air round the camera: snow, or ash. A few hundred small pieces that wrap round, so they are always just where they are looked at. */
UCLASS(NotBlueprintable)
class ATNWKOpeningSnowfall : public AActor
{
    GENERATED_BODY()

public:
    ATNWKOpeningSnowfall();
    virtual void Tick(float DeltaSeconds) override;

    void Build();
    /** 0 is none, 1 is thick. Ash is grey, smaller and slower. */
    void SetFall(float InAmount, bool bInAsh = false);
    /** None falls in here (a roof). */
    void SetRoof(const FBox& InRoof) { Roof = InRoof; }

private:
    struct FFlake
    {
        FVector At = FVector::ZeroVector;
        float Sway = 0.0f;
        float Speed = 80.0f;
        float Size = 2.0f;
    };
    TArray<FFlake> Flakes;
    TArray<FTransform> Places;
    UPROPERTY(Transient)
    TObjectPtr<UInstancedStaticMeshComponent> Pieces;
    FBox Roof = FBox(ForceInit);
    float Amount = 0.0f;
    float Age = 0.0f;
    bool bAsh = false;
};

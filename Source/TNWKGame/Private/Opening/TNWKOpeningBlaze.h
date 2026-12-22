// The Names We Keep: unofficial fan concept. The bunkhouse at Black Creek burning, for P02's memory. TEMP, like the campfire:
// the Fire System (US-GPL) takes it over, and until then these two are the only things that may light anything in fire's colour.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TNWKOpeningBlaze.generated.h"

class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;

/**
 * Stands where the bunkhouse does. It takes hold at the far end and comes towards the door as its level rises: the far roof,
 * then light in the cracks and under the door, then the near roof and the gable. Every flicker is slow and shallow (under
 * eight percent, under twice a second), so nothing here can count as a flash.
 */
UCLASS(NotBlueprintable)
class ATNWKOpeningBlaze : public AActor
{
    GENERATED_BODY()

public:
    ATNWKOpeningBlaze();
    virtual void Tick(float DeltaSeconds) override;

    void Build();
    /** 0 is out, 1 is all of it. It grows towards this unless told to be there at once. */
    void SetLevel(float InLevel, bool bAtOnce = false);
    float GetLevel() const { return Level; }
    /** The two leaves stand open on the fire inside. */
    void SetDoorOpen(bool bOpen);

private:
    struct FTongue
    {
        TWeakObjectPtr<UStaticMeshComponent> Mesh;
        FVector Size = FVector::OneVector;
        /** The level at which it catches. */
        float From = 0.0f;
        float Own = 0.0f;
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
    };
    void Tongue(const FVector& Foot, const FVector& Size, float From, float Glow);
    void Crack(const FVector& At, const FVector& Size, float From, float Glow);
    void Puff(const FVector& From, float Size, float Life, float Starts);
    UPointLightComponent* Light(const FVector& At, float Radius, bool bShadow);
    void Show();

    TArray<FTongue> Tongues;
    TArray<FCrack> Cracks;
    TArray<FPuff> Puffs;
    /** Keeps the smoke's and the cracks' own materials. */
    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInstanceDynamic>> Materials;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> Doorway;
    UPROPERTY(Transient)
    TObjectPtr<UPointLightComponent> DoorLight;
    UPROPERTY(Transient)
    TObjectPtr<UPointLightComponent> RoofLight;
    float Level = 0.0f;
    float Wanted = 0.0f;
    float Age = 0.0f;
    bool bOpen = false;
};
